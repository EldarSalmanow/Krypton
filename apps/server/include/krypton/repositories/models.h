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
        std::string token;
    };

    struct ContactRelation {
        auto Peer(
            std::string_view self_id
        ) const -> const User & {
            assert(requester.id == self_id || recipient.id == self_id);

            return requester.id == self_id ? recipient : requester;
        }

        std::string request_id;
        User requester;
        User recipient;
        bool accepted = false;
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
        auto IsConnected() const -> bool {
            return !connection_id.empty();
        }

        User user;
        std::string connection_id;
    };

    struct ChatRoom {
        auto Participant(
            std::string_view user_id
        ) const -> const ChatParticipant & {
            assert(creator.user.id == user_id || peer.user.id == user_id);

            return creator.user.id == user_id ? creator : peer;
        }

        auto Other(
            std::string_view user_id
        ) const -> const ChatParticipant & {
            assert(creator.user.id == user_id || peer.user.id == user_id);

            return creator.user.id == user_id ? peer : creator;
        }

        auto IsConnected(
            std::string_view user_id
        ) const -> bool {
            return !closed && Participant(user_id).IsConnected();
        }

        auto BothConnected() const -> bool {
            return !closed && creator.IsConnected() && peer.IsConnected();
        }

        auto HasConnection(
            std::string_view user_id,
            std::string_view connection_id
        ) const -> bool {
            return IsConnected(user_id) && Participant(user_id).connection_id == connection_id;
        }

        auto MatchesConnections(
            std::string_view user_id,
            std::string_view self_connection_id,
            std::string_view peer_connection_id
        ) const -> bool {
            return BothConnected() &&
                   Participant(user_id).connection_id == self_connection_id &&
                   Other(user_id).connection_id == peer_connection_id;
        }

        std::string id;
        ChatParticipant creator;
        ChatParticipant peer;
        api::v1::CipherSettings cipher;
        bool closed = false;
    };

} // namespace krypton::server

#endif //KRYPTON_SERVER_MODELS_H
