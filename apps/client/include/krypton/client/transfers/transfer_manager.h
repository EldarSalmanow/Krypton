#pragma once

#include <krypton/api/chat.h>
#include <krypton/client/models/ui_types.h>
#include <krypton/client/sessions/key_exchange_manager.h>

#include <QObject>
#include <QThreadPool>
#include <QUrl>
#include <QVariantMap>

#include <chrono>
#include <map>
#include <stop_token>

namespace krypton::client {

    class GrpcGateway;

    class TransferManager final : public QObject {
        Q_OBJECT

    public:
        struct Cipher {
            core::CipherSettings settings;
            SessionKey key;
        };

        explicit TransferManager(std::function<std::optional<Cipher>(const QString &)> resolve);
        ~TransferManager() override;

        auto Upload() const -> QVariantMap { return upload_progress_; }
        auto Download() const -> QVariantMap { return download_progress_; }
        auto Send(std::shared_ptr<GrpcGateway> server, QString chat, Cipher cipher, Message message, QUrl file) -> void;
        auto Receive(const api::v1::CipherFragment &fragment) -> void;
        auto Resume() -> void;
        auto CancelUpload() -> void;
        auto CancelDownload() -> void;
        auto Drop(const QString &chat) -> void;
        auto Reset() -> void;

    signals:
        void ProgressChanged();
        void Failed(QString error);
        void Completed(QString chat, QString id, bool outgoing, Message message);

    private:
        struct Job {
            QString chat;
            QString id;
            bool outgoing;
            std::stop_source stop;
        };
        struct Incoming {
            QString chat;
            api::CipherDownload transfer;
            std::chrono::steady_clock::time_point updated;
        };

        using Progress = std::function<void(const QString &, double)>;
        using Task = std::function<Message(std::stop_token, const Progress &)>;
        auto Start(QString chat, QString id, bool outgoing, const QString &stage, Task task) -> void;
        auto JobFor(bool outgoing) -> std::shared_ptr<Job> &;
        auto Report(bool outgoing, const QString &stage = {}, double value = 0) -> void;

        std::function<std::optional<Cipher>(const QString &)> resolve_;
        std::map<QString, Incoming> incoming_;
        std::shared_ptr<Job> upload_, download_;
        QVariantMap upload_progress_, download_progress_;
        QThreadPool workers_;
    };
}
