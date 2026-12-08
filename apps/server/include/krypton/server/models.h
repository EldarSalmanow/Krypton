#ifndef KRYPTON_SERVER_MODELS_H
#define KRYPTON_SERVER_MODELS_H

#include <krypton/core/symmetric/cipher_settings.h>

#include <string>


namespace krypton::server {

    struct User {
        std::string id;
        std::string login;
    };

    struct Session {
        User user;
        std::string token_digest;
    };

    struct AuthResult {
        User user;
        std::string access_token;
    };

    struct ContactRelation {
        std::string request_id;
        User requester;
        User recipient;
        bool accepted;

        auto Peer(
            const std::string &user_id
        ) const -> const User & {
            return requester.id == user_id ? recipient : requester;
        }
    };

    struct ChatParticipant {
        User user;
        std::string connection_id;
        std::string session_digest;
    };

    enum class PresenceChange { Join, Leave, LeaveBoth };

    struct ChatRoom {
        std::string id;
        ChatParticipant creator;
        ChatParticipant peer;
        core::CipherSettings cipher;
        bool closed;

        auto Participant(
            const std::string &user_id
        ) const -> const ChatParticipant & {
            return creator.user.id == user_id ? creator : peer;
        }

        auto Other(
            const std::string &user_id
        ) const -> const ChatParticipant & {
            return creator.user.id == user_id ? peer : creator;
        }

        auto IsConnected(
            const Session &session
        ) const -> bool {
            return !closed && Participant(session.user.id).session_digest == session.token_digest;
        }
    };

    struct ChatPeer {
    std::string chat_id;
    std::string peer_id;
};

} // namespace krypton::server

#endif //KRYPTON_SERVER_MODELS_H
