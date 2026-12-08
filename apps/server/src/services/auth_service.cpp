#include <krypton/services/auth_service.h>
#include <krypton/repositories/user_repository.h>
#include <krypton/server/validation.h>


namespace krypton::server::services {

    namespace {
        constexpr std::string_view HEX = "0123456789abcdef";

        auto ValidPassword(
            std::string_view password
        ) -> bool {
            return !password.empty() && password.size() <= 1024;
        }

    } // namespace

    AuthService::AuthService(
        config::SecurityConfig config,
        std::shared_ptr<repositories::UserRepository> users,
        std::shared_ptr<core::IHasher> hasher,
        std::shared_ptr<events::EventSubscriptions> events
    ) : config_(config),
        users_(std::move(users)),
        hasher_(std::move(hasher)),
        events_(std::move(events)),
        dummy_hash_(hasher_->Hash(core::GenerateToken())) {}

    auto AuthService::Register(
        const std::string &login,
        const std::string &password
    ) -> AuthResult {
        if (!IsValidLogin(login) || !ValidPassword(password)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid login or password");
        }

        const auto token = core::GenerateToken();
        const auto digest = core::Sha256Hex(token);
        const auto hash = hasher_->Hash(password);
        const auto user = users_->Register(login, hash, digest, config_.token_ttl_minutes);

        return AuthResult {
            .user = user,
            .access_token = token
        };
    }

    auto AuthService::Login(
        const std::string &login,
        const std::string &password
    ) -> AuthResult {
        if (!IsValidLogin(login) || !ValidPassword(password)) {
            throw Error(ErrorCode::Unauthenticated, "Invalid login or password");
        }

        auto credentials = users_->FindCredentials(login);

        const auto &hash = credentials ? credentials->password_hash : dummy_hash_;

        if (!hasher_->Verify(password, hash) || !credentials) {
            throw Error(ErrorCode::Unauthenticated, "Invalid login or password");
        }

        const auto user = std::move(credentials->user);
        const auto token = core::GenerateToken();
        const auto digest = core::Sha256Hex(token);
        const auto rooms = users_->ReplaceSession(user.id, digest, config_.token_ttl_minutes);

        ReportDisconnects(user.id, rooms);

        return AuthResult {
            .user = user,
            .access_token = token
        };
    }

    auto AuthService::Authenticate(
        std::string_view token
    ) -> Session {
        if (token.size() != 64 || token.find_first_not_of(HEX) != token.npos) {
            throw Error(ErrorCode::Unauthenticated, "Invalid bearer token");
        }

        const auto session = users_->FindSession(core::Sha256Hex(token));

        if (!session) {
            throw Error(ErrorCode::Unauthenticated, "Session expired or revoked");
        }

        return *session;
    }

    auto AuthService::Logout(
        const Session &session
    ) -> void {
        const auto rooms = users_->RevokeSession(session.token_digest);

        ReportDisconnects(session.user.id, rooms);
    }

    auto AuthService::ReportDisconnects(
        const std::string &user_id,
        const std::vector<ChatRoom> &rooms
    ) -> void {
        for (const auto &room : rooms) {
            events_->ChatChanged(room.Other(user_id).user.id, room.id, api::v1::ChatLifecycleEvent::PEER_LEFT);
        }
    }

} // namespace krypton::server::services
