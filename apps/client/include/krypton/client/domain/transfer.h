#ifndef KRYPTON_CLIENT_TRANSFER_H
#define KRYPTON_CLIENT_TRANSFER_H

#include <string>


namespace krypton::client {

    struct TransferId {
        auto operator==(const TransferId &) const -> bool = default;

        std::string chat_id;
        std::string value;
        bool outgoing;
    };

    enum class TransferStage {
        Reading,
        Encrypting,
        Uploading,
        Receiving,
        WaitingForKey,
        Queued,
        Decrypting
    };

    struct TransferSummary {
        TransferId id;
        std::string peer;
        TransferStage stage;
        double progress = 0;
    };

} // namespace krypton::client

#endif //KRYPTON_CLIENT_TRANSFER_H
