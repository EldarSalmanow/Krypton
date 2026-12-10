#ifndef KRYPTON_SERVER_MODELS_H
#define KRYPTON_SERVER_MODELS_H

#include <chat.pb.h>

#include <string_view>


namespace krypton::server {

    struct User {
        std::string id;
        std::string login;
    };

    struct Credentials {
        User user;
        std::string password_hash;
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
        bool accepted = false;

        [[nodiscard]] auto Peer(std::string_view self_id) const -> const User & {
            return requester.id == self_id ? recipient : requester;
        }
    };

    enum class PresenceChange {
        Join,
        Leave,
        LeaveBoth
    };

    struct ChatPeer {
        std::string chat_id;
        std::string peer_id;
    };

    struct ChatParticipant {
        User user;
        std::string connection_id; // Пустая строка = отключён (NULL в БД)
    };

    struct ChatRoom {
        std::string id;
        ChatParticipant creator;
        ChatParticipant peer;
        api::v1::CipherSettings cipher;
        bool closed = false;

        [[nodiscard]] auto Participant(std::string_view user_id) const -> const ChatParticipant & {
            return creator.user.id == user_id ? creator : peer;
        }

        [[nodiscard]] auto Other(std::string_view user_id) const -> const ChatParticipant & {
            return creator.user.id == user_id ? peer : creator;
        }

        [[nodiscard]] auto IsConnected(std::string_view user_id) const -> bool {
            return !closed && !Participant(user_id).connection_id.empty();
        }

        [[nodiscard]] auto IsConnected(const Session &session) const -> bool {
            return IsConnected(session.user.id);
        }
    };

} // namespace krypton::server

#endif //KRYPTON_SERVER_MODELS_H
