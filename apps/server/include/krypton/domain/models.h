#ifndef KRYPTON_MODELS_H
#define KRYPTON_MODELS_H

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>


namespace krypton::server::domain {

    inline auto IsUuid(std::string_view value) -> bool {
        constexpr std::string_view HEX = "0123456789abcdef";
        if (value.size() != 36) {
            return false;
        }
        for (std::size_t i = 0; i < value.size(); ++i) {
            const auto separator = i == 8 || i == 13 || i == 18 || i == 23;
            if (separator ? value[i] != '-' : HEX.find(value[i]) == HEX.npos) {
                return false;
            }
        }
        return true;
    }

    enum class ErrorCode {
        InvalidArgument, Unauthenticated, NotFound, AlreadyExists,
        FailedPrecondition, ResourceExhausted, Unavailable, Cancelled
    };

    class Error final : public std::runtime_error {
    public:
        Error(ErrorCode code, const char *message) : std::runtime_error(message), code_(code) {}

        auto Code() const -> ErrorCode { return code_; }

    private:
        ErrorCode code_;
    };

    inline auto RequireUuid(std::string_view value) -> void {
        if (!IsUuid(value)) {
            throw Error(ErrorCode::InvalidArgument, "Expected a UUID");
        }
    }

    inline auto IsValidLogin(std::string_view login) -> bool {
        if (login.empty() || login.size() > 64) {
            return false;
        }
        for (const unsigned char ch : login) {
            if (ch < 0x20 || ch == 0x7f) {
                return false;
            }
        }
        return true;
    }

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
        bool accepted;

        auto Peer(const std::string &user_id) const -> const User & {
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

        auto Participant(const std::string &user_id) const -> const ChatParticipant & {
            return creator.user.id == user_id ? creator : peer;
        }

        auto Other(const std::string &user_id) const -> const ChatParticipant & {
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

    struct ContactEvent {
        enum class Type { RequestReceived, RequestAccepted, RequestRejected, ContactRemoved };

        Type type;
        User user;
        std::string request_id;
    };

    struct ChatEvent {
        enum class Type { Created, Closed, PeerJoined, PeerLeft };

        Type type;
        ChatRoom room;
    };

    struct DhEvent {
        DhHandshakePacket packet;
        std::string sender_connection_id;
        std::string recipient_connection_id;
    };

    using ControlEvent = std::variant<ContactEvent, ChatEvent, DhEvent>;

} // namespace krypton::server::domain

#endif //KRYPTON_MODELS_H
