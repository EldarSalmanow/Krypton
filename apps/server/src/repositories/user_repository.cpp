#include <krypton/repositories/user_repository.h>
#include <krypton/server/error.h>

#include <utility>


namespace krypton::server::repositories {

    namespace {

        auto DisconnectUserChats(
            pqxx::work &tx,
            const std::string &user_id
        ) -> std::vector<ChatPeer> {
            const auto rows = tx.exec(R"sql(
                UPDATE chats
                SET creator_connection = CASE WHEN creator_id = $1 THEN NULL ELSE creator_connection END,
                    peer_connection    = CASE WHEN peer_id = $1    THEN NULL ELSE peer_connection    END
                WHERE NOT closed
                  AND ((creator_id = $1 AND creator_connection IS NOT NULL)
                    OR (peer_id = $1    AND peer_connection IS NOT NULL))
                RETURNING id, CASE WHEN creator_id = $1 THEN peer_id ELSE creator_id END
            )sql", pqxx::params{user_id});

            std::vector<ChatPeer> disconnected;
            disconnected.reserve(rows.size());

            for (const auto row : rows) {
                disconnected.push_back({
                    .chat_id = row[0].as<std::string>(),
                    .peer_id = row[1].as<std::string>()
                });
            }

            return disconnected;
        }

        auto UpsertSession(
            pqxx::work &tx,
            const std::string &user_id,
            const std::string &digest,
            std::uint32_t ttl_minutes
        ) -> void {
            tx.exec(R"sql(
                INSERT INTO sessions (user_id, token_digest, expires_at)
                VALUES ($1, $2, CURRENT_TIMESTAMP + $3::integer * interval '1 minute')
                ON CONFLICT (user_id) DO UPDATE
                SET token_digest = EXCLUDED.token_digest,
                    expires_at   = EXCLUDED.expires_at
            )sql", pqxx::params{user_id, digest, ttl_minutes});
        }

    } // namespace

    UserRepository::UserRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : IRepository(std::move(storage)) {}

    auto UserRepository::Register(
        const std::string &login,
        const std::string &password_hash,
        const std::string &token_digest,
        std::uint32_t ttl_minutes
    ) -> User {
        return storage_->Transaction([&] (pqxx::work &tx) {
            const auto rows = tx.exec(R"sql(
                INSERT INTO users (login, password_hash) VALUES ($1, $2)
                ON CONFLICT (login) DO NOTHING RETURNING id
            )sql", pqxx::params{login, password_hash});

            if (rows.empty()) {
                throw Error(ErrorCode::AlreadyExists, "Login is already registered");
            }

            User user{
                .id = rows.front()[0].as<std::string>(),
                .login = login
            };

            UpsertSession(tx, user.id, token_digest, ttl_minutes);

            return user;
        });
    }

    auto UserRepository::FindCredentials(
        const std::string &login
    ) -> std::optional<Credentials> {
        const auto rows = storage_->Execute(
            R"sql(SELECT id, password_hash FROM users WHERE login = $1)sql",
            pqxx::params{login}
        );

        if (rows.empty()) {
            return std::nullopt;
        }

        const auto row = rows.front();

        return Credentials {
            .user = {
                .id = row[0].as<std::string>(),
                .login = login
            },
            .password_hash = row[1].as<std::string>()
        };
    }

    auto UserRepository::ReplaceSession(
        const std::string &user_id,
        const std::string &token_digest,
        std::uint32_t ttl_minutes
    ) -> std::vector<ChatPeer> {
        return storage_->Transaction([&] (pqxx::work &tx) {
            tx.exec(
                R"sql(SELECT 1 FROM users WHERE id = $1 FOR UPDATE)sql",
                pqxx::params{user_id}
            );

            auto disconnected = DisconnectUserChats(tx, user_id);

            UpsertSession(tx, user_id, token_digest, ttl_minutes);

            return disconnected;
        });
    }

    auto UserRepository::FindSession(
        std::string token_digest
    ) -> std::optional<Session> {
        const auto rows = storage_->Execute(R"sql(
            SELECT u.id, u.login
            FROM sessions s
            JOIN users u ON u.id = s.user_id
            WHERE s.token_digest = $1 AND s.expires_at > CURRENT_TIMESTAMP
        )sql", pqxx::params{token_digest});

        if (rows.empty()) {
            return std::nullopt;
        }

        const auto row = rows.front();

        return Session {
            .user = {
                .id = row[0].as<std::string>(),
                .login = row[1].as<std::string>()
            },
            .token_digest = std::move(token_digest)
        };
    }

    auto UserRepository::RevokeSession(
        const std::string &token_digest
    ) -> std::vector<ChatPeer> {
        return storage_->Transaction([&] (pqxx::work &tx) {
            const auto rows = tx.exec(
                R"sql(DELETE FROM sessions WHERE token_digest = $1 RETURNING user_id)sql",
                pqxx::params{token_digest}
            );

            if (rows.empty()) {
                return std::vector<ChatPeer>{};
            }

            return DisconnectUserChats(tx, rows.front()[0].as<std::string>());
        });
    }

} // namespace krypton::server::repositories
