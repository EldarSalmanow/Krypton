#ifndef KRYPTON_CLIENT_TRANSFER_SERVICE_H
#define KRYPTON_CLIENT_TRANSFER_SERVICE_H

#include <krypton/api/transfer.h>
#include <krypton/client/app/config.h>
#include <krypton/client/domain/chat.h>
#include <krypton/client/domain/message.h>
#include <krypton/client/domain/transfer.h>

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QTimer>

#include <chrono>
#include <filesystem>
#include <functional>
#include <list>
#include <optional>
#include <stop_token>
#include <vector>


namespace krypton::client::network {
    class GrpcClient;
}


namespace krypton::client::services {

    class TransferWorker : public QObject {
        Q_OBJECT

    public:
        using Progress = std::function<void(TransferStage, double)>;

    protected:
        using Operation = std::function<Result<Message>(std::stop_token, const Progress &)>;

        TransferWorker();

    public:
        ~TransferWorker() override;

        auto IsBusy() const -> bool;

        virtual auto Transfers() const -> std::vector<TransferSummary>;

        virtual auto Cancel(
            const TransferId &id
        ) -> void;

        virtual auto CancelAll(
            const std::string &chat_id
        ) -> void;

        virtual auto Stop() -> void;

    Q_SIGNALS:
        void ProgressChanged();

        void Completed(
            const TransferId &id,
            const Message &message
        );

        void Failed(
            Error error
        );

    protected:
        auto Start(
            TransferSummary transfer,
            Operation operation
        ) -> void;

        virtual auto OnFinished() -> void;

    private:
        std::optional<TransferSummary> current_;
        std::stop_source stop_;
        QFutureWatcher<Result<Message>> watcher_;
    };

    class MessageSender final : public TransferWorker {
    public:
        explicit MessageSender(
            network::GrpcClient &grpc
        );

    public:
        auto SendText(
            const Chat &chat,
            const std::string &text
        ) -> Result<>;

        auto SendFile(
            const Chat &chat,
            const std::filesystem::path &path
        ) -> Result<>;

    private:
        auto CheckReady(
            const Chat &chat
        ) const -> Result<>;

        network::GrpcClient &grpc_;
    };

    class MessageReceiver final : public TransferWorker {
    public:
        explicit MessageReceiver(
            TransferConfig config
        );

    public:
        auto ReceiveFragment(
            const Chat &chat,
            const api::v1::Fragment &fragment
        ) -> Result<>;

        auto OnChatReady(
            const Chat &chat
        ) -> void;

        auto Transfers() const -> std::vector<TransferSummary> override;

        auto Cancel(
            const TransferId &id
        ) -> void override;

        auto CancelAll(
            const std::string &chat_id
        ) -> void override;

        auto Stop() -> void override;

    private:
        struct PendingMessage {
            TransferId id;
            std::string peer;
            api::v1::CipherSettings settings;
            SessionKeyPtr key;
            api::TransferReader reader;
            api::EncryptedData data;
            std::chrono::steady_clock::time_point updated;

            auto IsReady() const -> bool;

            auto Status() const -> TransferSummary;
        };

        auto OnFinished() -> void override;

        auto DecryptNext() -> void;

        auto RemoveExpired() -> void;

    private:
        TransferConfig config_;
        QTimer timer_;
        QElapsedTimer progress_timer_;
        std::list<PendingMessage> pending_;
    };

    class TransferService final : public QObject {
        Q_OBJECT

    public:
        TransferService(
            network::GrpcClient &grpc,
            TransferConfig config
        );

    public:
        auto Sender() -> MessageSender &;

        auto Receiver() -> MessageReceiver &;

        auto Cancel(
            const TransferId &id
        ) -> void;

        auto CancelAll(
            const std::string &chat_id
        ) -> void;

        auto Stop() -> void;

    Q_SIGNALS:
        void TransfersChanged(
            std::vector<TransferSummary> transfers
        );

        void TransferCompleted(
            const TransferId &id,
            const Message &message
        );

        void ErrorOccurred(
            Error error
        );

    private:
        auto PublishTransfers() -> void;

    private:
        MessageSender sender_;
        MessageReceiver receiver_;
    };

} // namespace krypton::client::services

#endif //KRYPTON_CLIENT_TRANSFER_SERVICE_H
