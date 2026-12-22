#ifndef KRYPTON_CLIENT_MESSAGE_CIPHER_H
#define KRYPTON_CLIENT_MESSAGE_CIPHER_H

#include <krypton/api/transfer.h>
#include <krypton/client/domain/key_exchange.h>
#include <krypton/client/domain/message.h>

#include <chat.pb.h>

#include <functional>
#include <stop_token>


namespace krypton::client {

    class MessageCipher {
    public:
        using Progress = std::function<void(double)>;

        MessageCipher(
            api::v1::CipherSettings settings,
            SessionKeyPtr key
        );

    public:
        auto Encrypt(
            const Message &message,
            const Progress &progress = {},
            std::stop_token stop = {}
        ) const -> Result<api::EncryptedData>;

        auto Decrypt(
            api::EncryptedData encrypted,
            const Progress &progress = {},
            std::stop_token stop = {}
        ) const -> Result<Message>;

    private:
        api::v1::CipherSettings settings_;
        SessionKeyPtr key_;
    };

} // namespace krypton::client

#endif //KRYPTON_CLIENT_MESSAGE_CIPHER_H
