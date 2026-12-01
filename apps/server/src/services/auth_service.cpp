#include <krypton/services/auth_service.h>


namespace krypton::server::services {
    using namespace domain;

    namespace {
        constexpr std::string_view HEX = "0123456789abcdef";

        auto ValidPassword(std::string_view password) -> bool {
            return !password.empty() && password.size() <= 1024;
        }
    } // namespace

    AuthService::AuthService(
        config::SecurityConfig config, std::shared_ptr<IUserRepository> users,
        std::shared_ptr<security::IPasswordHasher> hasher, std::shared_ptr<security::ISessionTokens> tokens,
        std::shared_ptr<EventHub> events
    ) : config_(config), users_(std::move(users)), hasher_(std::move(hasher)), tokens_(std::move(tokens)),
        events_(std::move(events)), dummy_hash_(hasher_->Hash(tokens_->Generate())) {}

    auto AuthService::Register(const std::string &login, const std::string &password) -> AuthResult {
        if (!IsValidLogin(login) || !ValidPassword(password)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid login or password");
        }
        auto token = tokens_->Generate();
        const auto hash = hasher_->Hash(password);
        auto user = users_->Register(login, hash, tokens_->Digest(token), std::chrono::minutes(config_.token_ttl_minutes));
        return { std::move(user), std::move(token) };
    }

    auto AuthService::Login(const std::string &login, const std::string &password) -> AuthResult {
        if (!IsValidLogin(login) || !ValidPassword(password)) {
            throw Error(ErrorCode::Unauthenticated, "Invalid login or password");
        }
        auto credentials = users_->FindCredentials(login);
        const auto &hash = credentials ? credentials->password_hash : dummy_hash_;
        if (!hasher_->Verify(password, hash) || !credentials) {
            throw Error(ErrorCode::Unauthenticated, "Invalid login or password");
        }
        auto token = tokens_->Generate();
        const auto rooms = users_->OpenSession(
            credentials->user, tokens_->Digest(token), std::chrono::minutes(config_.token_ttl_minutes)
        );
        ReportDisconnects(credentials->user.id, rooms);
        return { std::move(credentials->user), std::move(token) };
    }

    auto AuthService::Authenticate(std::string_view token) -> Session {
        if (token.size() != 64 || token.find_first_not_of(HEX) != token.npos) {
            throw Error(ErrorCode::Unauthenticated, "Invalid bearer token");
        }
        auto session = users_->FindSession(tokens_->Digest(token));
        if (!session) {
            throw Error(ErrorCode::Unauthenticated, "Session expired or revoked");
        }
        return std::move(*session);
    }

    auto AuthService::Logout(const Session &session) -> void {
        ReportDisconnects(session.user.id, users_->CloseSession(session));
    }

    auto AuthService::ReportDisconnects(const std::string &user_id, const std::vector<ChatRoom> &rooms) -> void {
        for (const auto &room : rooms) {
            events_->Publish(room.Other(user_id).user.id, ChatEvent{ChatEvent::Type::PeerLeft, room});
        }
    }

} // namespace krypton::server::services
