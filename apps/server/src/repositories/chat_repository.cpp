#include <krypton/repositories/chat_repository.h>
#include <krypton/server/error.h>


namespace krypton::server::repositories {

    namespace {

        auto ReadRoom(const pqxx::row_ref &row) -> ChatRoom {
            return {
                .id = row["id"].as<std::string>(),
                .creator = {
                    .user = {
                        .id = row["creator"].as<std::string>(),
                        .login = row["creator_login"].as<std::string>()
                    },
                    .connection_id = row["creator_connection"].as<std::string>(""),
                    .session_digest = row["creator_session"].as<std::string>("")
                },
                .peer = {
                    .user = {
                        .id = row["peer"].as<std::string>(),
                        .login = row["peer_login"].as<std::string>()
                    },
                    .connection_id = row["peer_connection"].as<std::string>(""),
                    .session_digest = row["peer_session"].as<std::string>("")
                },
                .cipher = {
                    .algorithm = static_cast<core::CipherAlgorithm>(row["algorithm"].as<int>()),
                    .mode = static_cast<core::CipherMode>(row["mode"].as<int>()),
                    .padding = static_cast<core::PaddingMode>(row["padding"].as<int>())
                },
                .closed = row["closed"].as<bool>()
            };
        }

        auto LoadChat(pqxx::work &tx, const std::string &id) -> ChatRoom {
            return ReadRoom(
                tx.exec("SELECT * FROM krypton_chat_details WHERE id = $1", pqxx::params{id}).one_row_ref()
            );
        }

        struct ChatLockInfo {
            bool closed;
            std::string peer_id;
        };

        auto LockChat(pqxx::work &tx, const User &user, const std::string &id) -> ChatLockInfo {
            const auto rows = tx.exec(R"sql(
                SELECT closed, CASE WHEN creator = $2 THEN peer ELSE creator END
                FROM krypton_chats
                WHERE id = $1 AND $2 IN (creator, peer)
                FOR UPDATE
            )sql", pqxx::params{id, user.id});

            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Chat not found");
            }

            return {
                .closed = rows.front()[0].as<bool>(),
                .peer_id = rows.front()[1].as<std::string>()
            };
        }

    } // namespace

    ChatRepository::ChatRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : IRepository(std::move(storage)) {}

    auto ChatRepository::Create(
        const User &user,
        const std::string &peer_id,
        core::CipherSettings cipher
    ) -> ChatRoom {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto contacts = tx.exec(R"sql(
                SELECT id FROM krypton_contacts
                WHERE LEAST(requester, recipient) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(requester, recipient) = GREATEST($1::uuid, $2::uuid)
                  AND accepted FOR KEY SHARE
            )sql", pqxx::params{user.id, peer_id});
            if (contacts.empty()) {
                throw Error(ErrorCode::FailedPrecondition, "A confirmed contact is required");
            }

            const auto chats = tx.exec(R"sql(
                INSERT INTO krypton_chats (creator, peer, contact_id, algorithm, mode, padding)
                VALUES ($1, $2, $3, $4, $5, $6) RETURNING id
            )sql", pqxx::params{
                user.id, peer_id, contacts.front()[0].as<std::string>(),
                static_cast<int>(cipher.algorithm), static_cast<int>(cipher.mode), static_cast<int>(cipher.padding)
            });
            return LoadChat(tx, chats.one_row_ref()[0].as<std::string>());
        });
    }

    auto ChatRepository::Close(const User &user, const std::string &chat_id) -> std::optional<std::string> {
        return storage_->Transaction([&](pqxx::work &tx) -> std::optional<std::string> {
            const auto info = LockChat(tx, user, chat_id);
            if (info.closed) {
                return std::nullopt;
            }
            tx.exec("UPDATE krypton_chats SET closed = true WHERE id = $1", pqxx::params{chat_id});
            tx.exec("DELETE FROM krypton_presence WHERE chat_id = $1", pqxx::params{chat_id});
            return info.peer_id;
        });
    }

    auto ChatRepository::SetConnected(
        const Session &session,
        const std::string &chat_id,
        PresenceChange change
    ) -> std::optional<ChatRoom> {
        return storage_->Transaction([&](pqxx::work &tx) -> std::optional<ChatRoom> {
            const auto sessions = tx.exec(R"sql(
                SELECT token_digest FROM krypton_sessions
                WHERE token_digest = $1 AND user_id = $2 AND expires_at > clock_timestamp() FOR KEY SHARE
            )sql", pqxx::params{session.token_digest, session.user.id});
            if (sessions.empty()) {
                throw Error(ErrorCode::Unauthenticated, "Session expired or revoked");
            }
            if (LockChat(tx, session.user, chat_id).closed) {
                throw Error(ErrorCode::FailedPrecondition, "Chat is closed");
            }

            const auto changed = change == PresenceChange::Join
                ? tx.exec(R"sql(
                    INSERT INTO krypton_presence (chat_id, user_id, session_digest) VALUES ($1, $2, $3)
                    ON CONFLICT (chat_id, user_id) DO NOTHING
                )sql", pqxx::params{chat_id, session.user.id, session.token_digest})
                : tx.exec(R"sql(
                    DELETE FROM krypton_presence AS participant USING krypton_presence AS own
                    WHERE own.chat_id = $1 AND own.user_id = $2 AND own.session_digest = $3
                      AND participant.chat_id = own.chat_id AND ($4 OR participant.user_id = own.user_id)
                )sql", pqxx::params{chat_id, session.user.id, session.token_digest, change == PresenceChange::LeaveBoth});

            if (changed.affected_rows() == 0) {
                return std::nullopt;
            }
            return LoadChat(tx, chat_id);
        });
    }

    auto ChatRepository::List(const User &user) -> std::vector<ChatRoom> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM krypton_chat_details WHERE $1 IN (creator, peer) AND NOT closed ORDER BY id
        )sql", pqxx::params{user.id});

        std::vector<ChatRoom> rooms;
        rooms.reserve(rows.size());
        for (const auto row : rows) {
            rooms.push_back(ReadRoom(row));
        }
        return rooms;
    }

    auto ChatRepository::Find(const User &user, const std::string &chat_id) -> std::optional<ChatRoom> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM krypton_chat_details WHERE id = $1 AND $2 IN (creator, peer)
        )sql", pqxx::params{chat_id, user.id});
        if (rows.empty()) {
            return std::nullopt;
        }
        return ReadRoom(rows.front());
    }

    auto ChatRepository::ClaimTransfer(const std::string &connection_id, const std::string &transfer_id) -> void {
        storage_->Transaction([&](pqxx::work &tx) {
            const auto presence = tx.exec(
                "SELECT 1 FROM krypton_presence WHERE connection_id = $1 FOR KEY SHARE",
                pqxx::params{connection_id}
            );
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
        });
    }

} // namespace krypton::server::repositories
