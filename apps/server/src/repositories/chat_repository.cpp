#include <krypton/repositories/chat_repository.h>

#include <krypton/api/validation.h>

#include <krypton/server/error.h>

#include <utility>


namespace krypton::server::repositories {

    namespace {

        auto ReadRoom(
            const pqxx::row_ref &row
        ) -> ChatRoom {
            api::v1::CipherSettings cipher;
            cipher.set_algorithm(static_cast<api::v1::CipherAlgorithm>(row["algorithm"].as<int>()));
            cipher.set_mode(static_cast<api::v1::CipherMode>(row["mode"].as<int>()));
            cipher.set_padding(static_cast<api::v1::PaddingMode>(row["padding"].as<int>()));

            return {
                .id = row["id"].as<std::string>(),
                .creator = {
                    .user = {
                        .id = row["creator_id"].as<std::string>(),
                        .login = row["creator_login"].as<std::string>()
                    },
                    .connection_id = row["creator_connection"].as<std::string>("")
                },
                .peer = {
                    .user = {
                        .id = row["peer_id"].as<std::string>(),
                        .login = row["peer_login"].as<std::string>()
                    },
                    .connection_id = row["peer_connection"].as<std::string>("")
                },
                .cipher = std::move(cipher),
                .closed = row["closed"].as<bool>()
            };
        }

        auto LoadChat(
            pqxx::work &tx,
            const std::string &id
        ) -> ChatRoom {
            const auto rows = tx.exec(
                R"sql(SELECT * FROM chat_details WHERE id = $1)sql",
                pqxx::params{id}
            );

            return ReadRoom(rows.one_row_ref());
        }

        struct LockedChatState {
            bool closed = false;
            std::string creator_id;
            std::string peer_id;
            bool creator_connected = false;
            bool peer_connected = false;
        };

        auto LockChat(
            pqxx::work &tx,
            const User &user,
            const std::string &chat_id
        ) -> LockedChatState {
            const auto rows = tx.exec(R"sql(
                SELECT closed,
                       creator_id,
                       peer_id,
                       (creator_connection IS NOT NULL) AS creator_connected,
                       (peer_connection IS NOT NULL)    AS peer_connected
                FROM chats
                WHERE id = $1 AND $2 IN (creator_id, peer_id)
                FOR UPDATE
            )sql", pqxx::params{chat_id, user.id});

            if (rows.empty()) {
                throw Error(ErrorCode::NotFound, "Chat not found");
            }

            const auto row = rows.front();

            return {
                .closed = row["closed"].as<bool>(),
                .creator_id = row["creator_id"].as<std::string>(),
                .peer_id = row["peer_id"].as<std::string>(),
                .creator_connected = row["creator_connected"].as<bool>(),
                .peer_connected = row["peer_connected"].as<bool>()
            };
        }

    } // namespace

    ChatRepository::ChatRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : IRepository(std::move(storage)) {}

    auto ChatRepository::Create(
        const User &user,
        const std::string &peer_id,
        const api::v1::CipherSettings &cipher
    ) -> ChatRoom {
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto contacts = tx.exec(R"sql(
                SELECT 1 FROM contacts
                WHERE LEAST(requester_id, recipient_id) = LEAST($1::uuid, $2::uuid)
                  AND GREATEST(requester_id, recipient_id) = GREATEST($1::uuid, $2::uuid)
                  AND accepted
                FOR KEY SHARE
            )sql", pqxx::params{user.id, peer_id});

            if (contacts.empty()) {
                throw Error(ErrorCode::FailedPrecondition, "A confirmed contact is required");
            }

            const auto inserted = tx.exec(R"sql(
                INSERT INTO chats (creator_id, peer_id, algorithm, mode, padding)
                VALUES ($1, $2, $3, $4, $5)
                RETURNING id
            )sql", pqxx::params{
                user.id, peer_id,
                static_cast<int>(cipher.algorithm()),
                static_cast<int>(cipher.mode()),
                static_cast<int>(cipher.padding())
            });

            return LoadChat(tx, inserted.one_row_ref()[0].as<std::string>());
        });
    }

    auto ChatRepository::Close(
        const User &user,
        const std::string &chat_id
    ) -> std::optional<std::string> {
        return storage_->Transaction([&](pqxx::work &tx) -> std::optional<std::string> {
            const auto state = LockChat(tx, user, chat_id);

            if (state.closed) {
                return std::nullopt;
            }

            tx.exec(
                R"sql(UPDATE chats SET closed = true, creator_connection = NULL, peer_connection = NULL WHERE id = $1)sql",
                pqxx::params{chat_id}
            );

            return (state.creator_id == user.id) ? state.peer_id : state.creator_id;
        });
    }

    auto ChatRepository::SetConnected(
        const Session &session,
        const std::string &chat_id,
        PresenceChange change
    ) -> std::optional<ChatRoom> {
        return storage_->Transaction([&](pqxx::work &tx) -> std::optional<ChatRoom> {
            const auto active = tx.exec(R"sql(
                SELECT 1 FROM sessions
                WHERE token = $1 AND user_id = $2 AND expires_at > clock_timestamp()
                FOR KEY SHARE
            )sql", pqxx::params{session.token, session.user.id});

            if (active.empty()) {
                throw Error(ErrorCode::Unauthenticated, "Session expired or revoked");
            }

            const auto state = LockChat(tx, session.user, chat_id);

            if (state.closed) {
                throw Error(ErrorCode::FailedPrecondition, "Chat is closed");
            }

            const bool is_creator = (state.creator_id == session.user.id);
            const bool self_connected = is_creator ? state.creator_connected : state.peer_connected;

            switch (change) {
                case PresenceChange::Join: {
                    if (self_connected) {
                        return std::nullopt;
                    }

                    tx.exec(
                        is_creator
                            ? R"sql(UPDATE chats SET creator_connection = gen_random_uuid() WHERE id = $1)sql"
                            : R"sql(UPDATE chats SET peer_connection = gen_random_uuid() WHERE id = $1)sql",
                        pqxx::params{chat_id}
                    );

                    break;
                }
                case PresenceChange::Leave: {
                    if (!self_connected) {
                        return std::nullopt;
                    }

                    tx.exec(
                        is_creator
                            ? R"sql(UPDATE chats SET creator_connection = NULL WHERE id = $1)sql"
                            : R"sql(UPDATE chats SET peer_connection = NULL WHERE id = $1)sql",
                        pqxx::params{chat_id}
                    );

                    break;
                }
                case PresenceChange::LeaveBoth: {
                    if (!state.creator_connected && !state.peer_connected) {
                        return std::nullopt;
                    }

                    tx.exec(
                        R"sql(UPDATE chats SET creator_connection = NULL, peer_connection = NULL WHERE id = $1)sql",
                        pqxx::params{chat_id}
                    );

                    break;
                }
            }

            return LoadChat(tx, chat_id);
        });
    }

    auto ChatRepository::List(
        const User &user
    ) -> std::vector<ChatRoom> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM chat_details
            WHERE $1 IN (creator_id, peer_id) AND NOT closed
            ORDER BY id
        )sql", pqxx::params{user.id});

        std::vector<ChatRoom> rooms;
        rooms.reserve(rows.size());

        for (const auto row : rows) {
            rooms.push_back(ReadRoom(row));
        }

        return rooms;
    }

    auto ChatRepository::RequireConnected(
        const User &user,
        const std::string &chat_id
    ) -> ChatRoom {
        if (!api::IsValidUUID(chat_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid chat ID");
        }

        auto room = Find(user, chat_id);

        if (!room) {
            throw Error(ErrorCode::NotFound, "Chat not found");
        }

        if (!room->BothConnected()) {
            throw Error(ErrorCode::FailedPrecondition, "Both participants must be connected to the chat");
        }

        return std::move(*room);
    }

    auto ChatRepository::Find(
        const User &user,
        const std::string &chat_id
    ) -> std::optional<ChatRoom> {
        const auto rows = storage_->Execute(R"sql(
            SELECT * FROM chat_details
            WHERE id = $1 AND $2 IN (creator_id, peer_id)
        )sql", pqxx::params{chat_id, user.id});

        if (rows.empty()) {
            return std::nullopt;
        }

        return ReadRoom(rows.front());
    }

} // namespace krypton::server::repositories
