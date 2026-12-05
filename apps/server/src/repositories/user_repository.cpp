#include <krypton/repositories/chat_repository.h>
#include <krypton/repositories/user_repository.h>
#include <krypton/server/error.h>


namespace krypton::server::repositories {
    namespace {
        auto InsertSession(
            pqxx::work &tx,
            const std::string &user_id,
            const std::string &digest,
            std::uint32_t ttl_minutes
        ) -> void {
            tx.exec(R"sql(
                INSERT INTO krypton_sessions (user_id, token_digest, expires_at)
                VALUES ($1, $2, CURRENT_TIMESTAMP + $3::integer * interval '1 minute')
            )sql", pqxx::params{user_id, digest, ttl_minutes});
        }

        auto DeleteSession(
            pqxx::work &tx,
            const std::string &digest
        ) -> std::vector<ChatRoom> {
            const auto sessions = tx.exec(
                "SELECT token_digest FROM krypton_sessions WHERE token_digest = $1 FOR UPDATE", pqxx::params{digest}
            );
            if (sessions.empty()) {
                return {};
            }

            auto rooms = ChatRepository::DisconnectSession(tx, digest);
            tx.exec("DELETE FROM krypton_sessions WHERE token_digest = $1", pqxx::params{digest});
            return rooms;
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
        return storage_->Transaction([&](pqxx::work &tx) {
            const auto rows = tx.exec(R"sql(
                INSERT INTO krypton_users (login, password_hash) VALUES ($1, $2)
                ON CONFLICT (login) DO NOTHING RETURNING id
            )sql", pqxx::params{login, password_hash});
            if (rows.empty()) {
                throw Error(ErrorCode::AlreadyExists, "Login is already registered");
            }

            User user{rows.front()[0].as<std::string>(), login};
            InsertSession(tx, user.id, token_digest, ttl_minutes);
            return user;
        });
    }

    auto UserRepository::FindCredentials(
        const std::string &login
    ) -> std::optional<Credentials> {
        const auto rows = storage_->Execute(
            "SELECT id, password_hash FROM krypton_users WHERE login = $1", pqxx::params{login}
        );
        if (rows.empty()) {
            return std::nullopt;
        }
        const auto row = rows.front();
        return Credentials{{row[0].as<std::string>(), login}, row[1].as<std::string>()};
    }

    auto UserRepository::ReplaceSession(
        const std::string &user_id,
        const std::string &token_digest,
        std::uint32_t ttl_minutes
    ) -> std::vector<ChatRoom> {
        return storage_->Transaction([&](pqxx::work &tx) {
            tx.exec("SELECT id FROM krypton_users WHERE id = $1 FOR UPDATE", pqxx::params{user_id});
            const auto previous = tx.exec(
                "SELECT token_digest FROM krypton_sessions WHERE user_id = $1", pqxx::params{user_id}
            );
            auto rooms = previous.empty()
                ? std::vector<ChatRoom>{}
                : DeleteSession(tx, previous.front()[0].as<std::string>());
            InsertSession(tx, user_id, token_digest, ttl_minutes);
            return rooms;
        });
    }

    auto UserRepository::FindSession(
        std::string token_digest
    ) -> std::optional<Session> {
        const auto rows = storage_->Execute(R"sql(
            SELECT u.id, u.login FROM krypton_sessions s JOIN krypton_users u ON u.id = s.user_id
            WHERE token_digest = $1 AND expires_at > CURRENT_TIMESTAMP
        )sql", pqxx::params{token_digest});
        if (rows.empty()) {
            return std::nullopt;
        }
        const auto row = rows.front();
        return Session{{row[0].as<std::string>(), row[1].as<std::string>()}, std::move(token_digest)};
    }

    auto UserRepository::RevokeSession(
        const std::string &token_digest
    ) -> std::vector<ChatRoom> {
        return storage_->Transaction([&](pqxx::work &tx) {
            return DeleteSession(tx, token_digest);
        });
    }

} // namespace krypton::server::repositories
