#include <krypton/repositories/chat_repository.h>
#include <krypton/server/error.h>

#include <algorithm>


namespace krypton::server::repositories {
    namespace {
        auto ReadRoom(
            const pqxx::row_ref &row
        ) -> ChatRoom {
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

        auto LoadChat(
            pqxx::work &tx,
            const std::string &id
        ) -> ChatRoom {
            return ReadRoom(tx.exec("SELECT * FROM krypton_chat_details WHERE id = $1", pqxx::params{id}).one_row_ref());
        }

        auto ReadRooms(
            const pqxx::result &rows
        ) -> std::vector<ChatRoom> {
            std::vector<ChatRoom> rooms;
            rooms.reserve(rows.size());
            for (const auto row : rows) {
                rooms.push_back(ReadRoom(row));
            }
            return rooms;
        }

        auto LoadRooms(
            pqxx::work &tx,
            const pqxx::result &ids
        ) -> std::vector<ChatRoom> {
            if (ids.empty()) {
                return {};
            }
            std::vector<std::string> chat_ids;
            chat_ids.reserve(ids.size());
            for (const auto row : ids) {
                chat_ids.push_back(row[0].as<std::string>());
            }
            return ReadRooms(tx.exec(
                "SELECT * FROM krypton_chat_details WHERE id = ANY($1::uuid[])", pqxx::params{tx, chat_ids}
            ));
        }

        auto LockChat(
            pqxx::work &tx,
            const User &user,
            const std::string &id
        ) -> bool {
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

    ChatRepository::ChatRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : IRepository(std::move(storage)) {}

    auto ChatRepository::Create(
        const User &user,
        const std::string &peer_id,
        CipherSettings cipher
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
                user.id, peer_id, contacts.front()[0].as<std::string>(), static_cast<int>(cipher.algorithm),
                static_cast<int>(cipher.mode), static_cast<int>(cipher.padding)
            });
            return LoadChat(tx, chats.one_row_ref()[0].as<std::string>());
        });
    }

    auto ChatRepository::Close(
        const User &user,
        const std::string &chat_id
    ) -> std::optional<ChatRoom> {
        return storage_->Transaction([&](pqxx::work &tx) -> std::optional<ChatRoom> {
            if (LockChat(tx, user, chat_id)) {
                return std::nullopt;
            }
            tx.exec("UPDATE krypton_chats SET closed = true WHERE id = $1", pqxx::params{chat_id});
            tx.exec("DELETE FROM krypton_presence WHERE chat_id = $1", pqxx::params{chat_id});
            return LoadChat(tx, chat_id);
        });
    }

    auto ChatRepository::SetConnected(
        const Session &session,
        const std::string &chat_id,
        bool connected
    ) -> std::optional<ChatRoom> {
        return storage_->Transaction([&](pqxx::work &tx) -> std::optional<ChatRoom> {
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
            return LoadChat(tx, chat_id);
        });
    }

    auto ChatRepository::List(
        const User &user
    ) -> std::vector<ChatRoom> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM krypton_chat_details WHERE $1 IN (creator, peer) AND NOT closed ORDER BY id
        )sql", pqxx::params{user.id});
        return ReadRooms(rows);
    }

    auto ChatRepository::Find(
        const User &user,
        const std::string &chat_id
    ) -> std::optional<ChatRoom> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM krypton_chat_details WHERE id = $1 AND $2 IN (creator, peer)
        )sql", pqxx::params{chat_id, user.id});
        if (rows.empty()) {
            return std::nullopt;
        }
        return ReadRoom(rows.front());
    }

    auto ChatRepository::ClaimTransfer(
        const std::string &connection_id,
        const std::string &transfer_id
    ) -> void {
        storage_->Transaction([&](pqxx::work &tx) {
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
        });
    }

    auto ChatRepository::CloseForContact(
        pqxx::work &tx,
        const std::string &contact_id
    ) -> std::vector<ChatRoom> {
        const auto chats = tx.exec(R"sql(
            UPDATE krypton_chats SET closed = true WHERE contact_id = $1 AND NOT closed RETURNING id
        )sql", pqxx::params{contact_id});
        tx.exec(R"sql(
            DELETE FROM krypton_presence WHERE chat_id IN (SELECT id FROM krypton_chats WHERE contact_id = $1)
        )sql", pqxx::params{contact_id});
        return LoadRooms(tx, chats);
    }

    auto ChatRepository::DisconnectSession(
        pqxx::work &tx,
        const std::string &token_digest
    ) -> std::vector<ChatRoom> {
        const auto chats = tx.exec(
            "DELETE FROM krypton_presence WHERE session_digest = $1 RETURNING chat_id", pqxx::params{token_digest}
        );
        auto rooms = LoadRooms(tx, chats);
        std::erase_if(rooms, [](const ChatRoom &room) { return room.closed; });
        return rooms;
    }

} // namespace krypton::server::repositories
