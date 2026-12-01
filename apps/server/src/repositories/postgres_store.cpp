#include <krypton/repositories/postgres_store.h>

#include "postgres_schema.h"

#include <pqxx/pqxx>

#include <condition_variable>
#include <mutex>


namespace krypton::server::repositories {
    namespace {
        using namespace domain;

        auto ReadContact(const pqxx::row_ref &row) -> ContactRelation {
            return {
                row["id"].as<std::string>(),
                { row["requester"].as<std::string>(), row["requester_login"].as<std::string>() },
                { row["recipient"].as<std::string>(), row["recipient_login"].as<std::string>() },
                row["accepted"].as<bool>()
            };
        }

        auto ReadChat(const pqxx::row_ref &row) -> ChatRoom {
            return {
                row["id"].as<std::string>(),
                {
                    { row["creator"].as<std::string>(), row["creator_login"].as<std::string>() },
                    row["creator_connection"].as<std::string>(""), row["creator_session"].as<std::string>("")
                },
                {
                    { row["peer"].as<std::string>(), row["peer_login"].as<std::string>() },
                    row["peer_connection"].as<std::string>(""), row["peer_session"].as<std::string>("")
                },
                {
                    static_cast<CipherAlgorithm>(row["algorithm"].as<int>()),
                    static_cast<CipherMode>(row["mode"].as<int>()),
                    static_cast<PaddingMode>(row["padding"].as<int>())
                },
                row["closed"].as<bool>()
            };
        }

        auto LoadChat(pqxx::transaction_base &tx, const std::string &id) -> ChatRoom {
            return ReadChat(tx.exec("SELECT * FROM krypton_chat_details WHERE id = $1", pqxx::params{id}).one_row_ref());
        }

        auto FindTarget(pqxx::transaction_base &tx, const std::string &target) -> std::string {
            if (IsUuid(target)) {
                const auto rows = tx.exec("SELECT id FROM krypton_users WHERE id = $1", pqxx::params{target});
                if (!rows.empty()) {
                    return rows.front()[0].as<std::string>();
                }
            }
            const auto rows = tx.exec("SELECT id FROM krypton_users WHERE login = $1", pqxx::params{target});
            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "User not found");
            }
            return rows.front()[0].as<std::string>();
        }

        auto InsertSession(
            pqxx::work &tx, const std::string &id, const std::string &digest, std::chrono::minutes ttl
        ) -> void {
            tx.exec(R"sql(
                INSERT INTO krypton_sessions (user_id, token_digest, expires_at)
                VALUES ($1, $2, CURRENT_TIMESTAMP + $3::integer * interval '1 minute')
            )sql", pqxx::params{id, digest, ttl.count()});
        }

        auto RevokeSession(pqxx::work &tx, const std::string &digest) -> std::vector<ChatRoom> {
            const auto sessions = tx.exec(R"sql(
                SELECT token_digest FROM krypton_sessions WHERE token_digest = $1 FOR UPDATE
            )sql", pqxx::params{digest});
            if (sessions.empty()) {
                return {};
            }
            const auto chats = tx.exec(R"sql(
                DELETE FROM krypton_presence WHERE session_digest = $1 RETURNING chat_id
            )sql", pqxx::params{digest});
            tx.exec("DELETE FROM krypton_sessions WHERE token_digest = $1", pqxx::params{digest});
            std::vector<ChatRoom> rooms;
            for (const auto row : chats) {
                auto room = LoadChat(tx, row[0].as<std::string>());
                if (!room.closed) {
                    rooms.push_back(std::move(room));
                }
            }
            return rooms;
        }

        auto LockChat(pqxx::work &tx, const User &user, const std::string &id) -> bool {
            const auto rows = tx.exec(R"sql(
                SELECT closed FROM krypton_chats
                WHERE id = $1 AND $2 IN (creator, peer) FOR UPDATE
            )sql", pqxx::params{id, user.id});
            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Chat not found");
            }
            return rows.front()[0].as<bool>();
        }
    } // namespace

    class PostgresStore::Pool {
    public:
        explicit Pool(config::DatabaseConfig config)
            : connection_string_(std::move(config.connection_string)), connections_(config.pool_size) {}

        template<typename Operation>
        auto Use(Operation operation) {
            std::unique_lock lock(mutex_);
            available_.wait(lock, [this] { return !connections_.empty(); });
            auto connection = std::move(connections_.back());
            connections_.pop_back();
            lock.unlock();

            struct ReturnConnection {
                Pool &pool;
                std::unique_ptr<pqxx::connection> &connection;

                ~ReturnConnection() {
                    const std::lock_guard guard(pool.mutex_);
                    pool.connections_.push_back(std::move(connection));
                    pool.available_.notify_one();
                }
            } return_connection{*this, connection};

            try {
                if (!connection || !connection->is_open()) {
                    connection = std::make_unique<pqxx::connection>(connection_string_);
                }
                return operation(*connection);
            } catch (const pqxx::broken_connection &) {
                connection.reset();
                throw Error(ErrorCode::Unavailable, "PostgreSQL connection unavailable");
            }
        }

    private:
        std::string connection_string_;
        std::vector<std::unique_ptr<pqxx::connection>> connections_;
        std::mutex mutex_;
        std::condition_variable available_;
    };

    PostgresStore::PostgresStore(config::DatabaseConfig config) : pool_(std::make_unique<Pool>(std::move(config))) {
        pool_->Use([](pqxx::connection &connection) {
            pqxx::work tx(connection);
            tx.exec("SELECT pg_advisory_xact_lock(527688190)");
            tx.exec(POSTGRES_SCHEMA);
            tx.commit();
        });
    }

    PostgresStore::~PostgresStore() = default;

    auto PostgresStore::Register(
        const std::string &login, const std::string &hash, const std::string &token_digest,
        std::chrono::minutes ttl
    ) -> User {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            const auto rows = tx.exec(R"sql(
                INSERT INTO krypton_users (login, password_hash) VALUES ($1, $2)
                ON CONFLICT (login) DO NOTHING RETURNING id
            )sql", pqxx::params{login, hash});
            if (rows.empty()) {
                throw Error(ErrorCode::AlreadyExists, "Login is already registered");
            }
            User user{rows.front()[0].as<std::string>(), login};
            InsertSession(tx, user.id, token_digest, ttl);
            tx.commit();
            return user;
        });
    }

    auto PostgresStore::FindCredentials(const std::string &login) -> std::optional<Credentials> {
        return pool_->Use([&](pqxx::connection &connection) -> std::optional<Credentials> {
            pqxx::read_transaction tx(connection);
            const auto rows = tx.exec("SELECT id, password_hash FROM krypton_users WHERE login = $1", pqxx::params{login});
            if (rows.empty()) {
                return std::nullopt;
            }
            const auto row = rows.front();
            return Credentials{{row[0].as<std::string>(), login}, row[1].as<std::string>()};
        });
    }

    auto PostgresStore::OpenSession(const User &user, const std::string &token_digest, std::chrono::minutes ttl)
        -> std::vector<ChatRoom> {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            tx.exec("SELECT id FROM krypton_users WHERE id = $1 FOR UPDATE", pqxx::params{user.id});
            const auto previous = tx.exec(
                "SELECT token_digest FROM krypton_sessions WHERE user_id = $1", pqxx::params{user.id}
            );
            auto rooms = previous.empty() ? std::vector<ChatRoom>{} : RevokeSession(tx, previous.front()[0].as<std::string>());
            InsertSession(tx, user.id, token_digest, ttl);
            tx.commit();
            return rooms;
        });
    }

    auto PostgresStore::FindSession(const std::string &token_digest) -> std::optional<Session> {
        return pool_->Use([&](pqxx::connection &connection) -> std::optional<Session> {
            pqxx::read_transaction tx(connection);
            const auto rows = tx.exec(R"sql(
                SELECT u.id, u.login FROM krypton_sessions s JOIN krypton_users u ON u.id = s.user_id
                WHERE token_digest = $1 AND expires_at > CURRENT_TIMESTAMP
            )sql", pqxx::params{token_digest});
            if (rows.empty()) {
                return std::nullopt;
            }
            const auto row = rows.front();
            return Session{{row[0].as<std::string>(), row[1].as<std::string>()}, token_digest};
        });
    }

    auto PostgresStore::CloseSession(const Session &session) -> std::vector<ChatRoom> {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            auto rooms = RevokeSession(tx, session.token_digest);
            tx.commit();
            return rooms;
        });
    }

    auto PostgresStore::Request(const User &user, const std::string &target) -> ContactRelation {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            const auto target_id = FindTarget(tx, target);
            if (target_id == user.id) {
                throw Error(ErrorCode::InvalidArgument, "Cannot add yourself as a contact");
            }
            const auto rows = tx.exec(R"sql(
                INSERT INTO krypton_contacts (requester, recipient) VALUES ($1, $2)
                ON CONFLICT DO NOTHING RETURNING id
            )sql", pqxx::params{user.id, target_id});
            if (rows.empty()) {
                throw Error(ErrorCode::AlreadyExists, "Contact or pending request already exists");
            }
            auto relation = ReadContact(tx.exec(
                "SELECT * FROM krypton_contact_details WHERE id = $1", pqxx::params{rows.front()[0].as<std::string>()}
            ).one_row_ref());
            tx.commit();
            return relation;
        });
    }

    auto PostgresStore::Respond(const User &user, const std::string &request_id, bool accept) -> ContactRelation {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            const auto rows = tx.exec(R"sql(
                SELECT id FROM krypton_contacts
                WHERE id = $1 AND recipient = $2 AND NOT accepted FOR UPDATE
            )sql", pqxx::params{request_id, user.id});
            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Pending contact request not found");
            }
            auto relation = ReadContact(tx.exec(
                "SELECT * FROM krypton_contact_details WHERE id = $1", pqxx::params{request_id}
            ).one_row_ref());
            if (accept) {
                tx.exec("UPDATE krypton_contacts SET accepted = true WHERE id = $1", pqxx::params{request_id});
            } else {
                tx.exec("DELETE FROM krypton_contacts WHERE id = $1", pqxx::params{request_id});
            }
            relation.accepted = accept;
            tx.commit();
            return relation;
        });
    }

    auto PostgresStore::Remove(const User &user, const std::string &target)
        -> std::pair<ContactRelation, std::vector<ChatRoom>> {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            const auto target_id = FindTarget(tx, target);
            const auto rows = tx.exec(R"sql(
                SELECT id FROM krypton_contacts
                WHERE LEAST(requester, recipient) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(requester, recipient) = GREATEST($1::uuid, $2::uuid)
                  AND accepted FOR UPDATE
            )sql", pqxx::params{user.id, target_id});
            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Contact not found");
            }
            const auto id = rows.front()[0].as<std::string>();
            auto relation = ReadContact(tx.exec(
                "SELECT * FROM krypton_contact_details WHERE id = $1", pqxx::params{id}
            ).one_row_ref());
            const auto rooms = tx.exec(R"sql(
                UPDATE krypton_chats SET closed = true WHERE contact_id = $1 AND NOT closed RETURNING id
            )sql", pqxx::params{id});
            tx.exec(R"sql(
                DELETE FROM krypton_presence WHERE chat_id IN (SELECT id FROM krypton_chats WHERE contact_id = $1)
            )sql", pqxx::params{id});
            std::vector<ChatRoom> closed;
            for (const auto row : rooms) {
                closed.push_back(LoadChat(tx, row[0].as<std::string>()));
            }
            tx.exec("DELETE FROM krypton_contacts WHERE id = $1", pqxx::params{id});
            tx.commit();
            return std::pair{std::move(relation), std::move(closed)};
        });
    }

    auto PostgresStore::ListContacts(const User &user) -> std::vector<ContactRelation> {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::read_transaction tx(connection);
            const auto rows = tx.exec(R"sql(
                SELECT * FROM krypton_contact_details WHERE $1 IN (requester, recipient)
                ORDER BY requester_login, recipient_login
            )sql", pqxx::params{user.id});
            std::vector<ContactRelation> contacts;
            for (const auto row : rows) {
                contacts.push_back(ReadContact(row));
            }
            return contacts;
        });
    }

    auto PostgresStore::Create(const User &user, const std::string &peer_id, CipherSettings cipher) -> ChatRoom {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            const auto contacts = tx.exec(R"sql(
                SELECT id FROM krypton_contacts
                WHERE LEAST(requester, recipient) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(requester, recipient) = GREATEST($1::uuid, $2::uuid)
                  AND accepted FOR KEY SHARE
            )sql", pqxx::params{user.id, peer_id});
            if (contacts.empty()) {
                throw Error(ErrorCode::FailedPrecondition, "A confirmed contact is required");
            }
            const auto row = tx.exec(R"sql(
                INSERT INTO krypton_chats (creator, peer, contact_id, algorithm, mode, padding)
                VALUES ($1, $2, $3, $4, $5, $6) RETURNING id
            )sql", pqxx::params{
                user.id, peer_id, contacts.front()[0].as<std::string>(), static_cast<int>(cipher.algorithm),
                static_cast<int>(cipher.mode), static_cast<int>(cipher.padding)
            }).one_row();
            auto room = LoadChat(tx, row[0].as<std::string>());
            tx.commit();
            return room;
        });
    }

    auto PostgresStore::Find(const User &user, const std::string &chat_id) -> std::optional<ChatRoom> {
        return pool_->Use([&](pqxx::connection &connection) -> std::optional<ChatRoom> {
            pqxx::read_transaction tx(connection);
            const auto rows = tx.exec(R"sql(
                SELECT * FROM krypton_chat_details WHERE id = $1 AND $2 IN (creator, peer)
            )sql", pqxx::params{chat_id, user.id});
            if (rows.empty()) {
                return std::nullopt;
            }
            return ReadChat(rows.front());
        });
    }

    auto PostgresStore::ListChats(const User &user) -> std::vector<ChatRoom> {
        return pool_->Use([&](pqxx::connection &connection) {
            pqxx::read_transaction tx(connection);
            const auto rows = tx.exec(R"sql(
                SELECT * FROM krypton_chat_details WHERE $1 IN (creator, peer) AND NOT closed ORDER BY id
            )sql", pqxx::params{user.id});
            std::vector<ChatRoom> rooms;
            for (const auto row : rows) {
                rooms.push_back(ReadChat(row));
            }
            return rooms;
        });
    }

    auto PostgresStore::Close(const User &user, const std::string &chat_id) -> std::optional<ChatRoom> {
        return pool_->Use([&](pqxx::connection &connection) -> std::optional<ChatRoom> {
            pqxx::work tx(connection);
            if (LockChat(tx, user, chat_id)) {
                return std::nullopt;
            }
            tx.exec("UPDATE krypton_chats SET closed = true WHERE id = $1", pqxx::params{chat_id});
            tx.exec("DELETE FROM krypton_presence WHERE chat_id = $1", pqxx::params{chat_id});
            auto room = LoadChat(tx, chat_id);
            tx.commit();
            return room;
        });
    }

    auto PostgresStore::SetConnected(const Session &session, const std::string &chat_id, bool connected)
        -> std::optional<ChatRoom> {
        return pool_->Use([&](pqxx::connection &connection) -> std::optional<ChatRoom> {
            pqxx::work tx(connection);
            const auto sessions = tx.exec(R"sql(
                SELECT token_digest FROM krypton_sessions
                WHERE token_digest = $1 AND user_id = $2 AND expires_at > clock_timestamp() FOR KEY SHARE
            )sql", pqxx::params{session.token_digest, session.user.id});
            if (sessions.empty()) {
                throw Error(ErrorCode::Unauthenticated, "Session expired or revoked");
            }
            if (LockChat(tx, session.user, chat_id)) {
                throw Error(ErrorCode::FailedPrecondition, "Chat is closed");
            }
            const pqxx::params params{chat_id, session.user.id, session.token_digest};
            const auto changed = connected
                ? tx.exec(R"sql(
                    INSERT INTO krypton_presence (chat_id, user_id, session_digest) VALUES ($1, $2, $3)
                    ON CONFLICT (chat_id, user_id) DO NOTHING
                )sql", params)
                : tx.exec(R"sql(
                    DELETE FROM krypton_presence WHERE chat_id = $1 AND user_id = $2 AND session_digest = $3
                )sql", params);
            if (changed.affected_rows() == 0) {
                return std::nullopt;
            }
            auto room = LoadChat(tx, chat_id);
            tx.commit();
            return room;
        });
    }

    auto PostgresStore::ClaimTransfer(const std::string &connection_id, const std::string &transfer_id) -> void {
        pool_->Use([&](pqxx::connection &connection) {
            pqxx::work tx(connection);
            const auto presence = tx.exec(R"sql(
                SELECT connection_id FROM krypton_presence WHERE connection_id = $1 FOR KEY SHARE
            )sql", pqxx::params{connection_id});
            if (presence.empty()) {
                throw Error(ErrorCode::FailedPrecondition, "Chat connection changed before upload");
            }
            const auto claim = tx.exec(R"sql(
                INSERT INTO krypton_transfers (connection_id, transfer_id) VALUES ($1, $2)
                ON CONFLICT DO NOTHING
            )sql", pqxx::params{connection_id, transfer_id});
            if (claim.affected_rows() == 0) {
                throw Error(ErrorCode::AlreadyExists, "Transfer ID has already been used in this chat connection");
            }
            tx.commit();
        });
    }

} // namespace krypton::server::repositories
