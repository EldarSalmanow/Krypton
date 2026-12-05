#ifndef KRYPTON_SERVER_MODELS_H
#define KRYPTON_SERVER_MODELS_H

#include <cstdint>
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

    enum class CipherAlgorithm { MacGuffin = 1, RC6 };
    enum class CipherMode { ECB = 1, CBC, PCBC, CFB, OFB, CTR, RandomDelta };
    enum class PaddingMode { Zeros = 1, AnsiX923, Pkcs7, Iso10126 };

    struct CipherSettings {
        CipherAlgorithm algorithm;
        CipherMode mode;
        PaddingMode padding;
    };

    struct ChatParticipant {
        User user;
        std::string connection_id;
        std::string session_digest;
    };

    struct ChatRoom {
        std::string id;
        ChatParticipant creator;
        ChatParticipant peer;
        CipherSettings cipher;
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
    };

    struct DhHandshakePacket {
        std::string chat_id;
        std::string p;
        std::string g;
        std::string public_key;
    };

    enum class TransferState { Data, Completed, Aborted };

    struct CipherFragment {
        std::string chat_id;
        std::string transfer_id;
        std::uint64_t chunk_index;
        std::uint64_t total_chunks;
        std::string iv;
        std::string ciphertext;
        TransferState state;
    };

} // namespace krypton::server

#endif //KRYPTON_SERVER_MODELS_H
