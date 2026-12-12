#include <krypton/services/auth_service.h>
#include <krypton/repositories/user_repository.h>
#include <krypton/api/protocol.h>
#include <krypton/server/error.h>


namespace krypton::server::services {

    AuthService::AuthService(
        config::SecurityConfig config,
        std::shared_ptr<repositories::UserRepository> users,
        std::shared_ptr<core::IHasher> hasher,
        std::shared_ptr<events::EventSubscriptions> events
    ) : config_(config),
        users_(std::move(users)),
        hasher_(std::move(hasher)),
        events_(std::move(events)) {}

    auto AuthService::Register(
        const std::string &login,
        const std::string &password
    ) -> Session {
        if (!api::IsValidLogin(login) || !api::IsValidPassword(password)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid login or password");
        }

        const auto hash = hasher_->Hash(password);

        return users_->Register(login, hash, config_.token_ttl_minutes);
    }

    auto AuthService::Login(
        const std::string &login,
        const std::string &password
    ) -> Session {
        if (!api::IsValidLogin(login) || !api::IsValidPassword(password)) {
            throw Error(ErrorCode::Unauthenticated, "Invalid login or password");
        }

        auto credentials = users_->FindCredentials(login);

        if (!credentials || !hasher_->Verify(password, credentials->password_hash)) {
            throw Error(ErrorCode::Unauthenticated, "Invalid login or password");
        }

        auto [token, rooms] = users_->ReplaceSession(credentials->user.id, config_.token_ttl_minutes);

        ReportDisconnects(rooms);

        return Session {
            .user = std::move(credentials->user),
            .token = std::move(token)
        };
    }

    auto AuthService::Authenticate(
        const std::string &token
    ) -> Session {
        if (!api::IsValidUUID(token)) {
            throw Error(ErrorCode::Unauthenticated, "Invalid bearer token");
        }

        auto session = users_->FindSession(token);

        if (!session) {
            throw Error(ErrorCode::Unauthenticated, "Session expired or revoked");
        }

        return std::move(*session);
    }

    auto AuthService::Logout(
        const Session &session
    ) -> void {
        const auto rooms = users_->RevokeSession(session.token);

        ReportDisconnects(rooms);
    }

    auto AuthService::ReportDisconnects(
        const std::vector<ChatPeer> &chats
    ) -> void {
        for (const auto &[chat_id, peer_id] : chats) {
            events_->ChatChanged(peer_id, chat_id, api::v1::ChatEvent::PEER_LEFT);
        }
    }

} // namespace krypton::server::services
