#pragma once

#include <krypton/client/crypto.h>

#include <QMap>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariant>

#include <chrono>
#include <list>


namespace krypton::client {

    class Gateway;

    class Transfers final : public QObject {
        Q_OBJECT

    public:
        explicit Transfers(QObject *parent = nullptr);
        ~Transfers() override;

        auto Send(Gateway &gateway, const Chat &chat, Message message, const QUrl &file) -> void;
        auto Receive(const Chat &chat, const wire::Fragment &fragment) -> void;
        auto ProvideKey(const Chat &chat) -> void;

        auto Cancel(const QString &tag) -> void;
        auto Forget(const std::string &chat) -> void;
        auto Clear() -> void;

    Q_SIGNALS:
        void ProgressChanged(QVariantList operations);
        void Completed(QString chat, QString id, bool outgoing, Message message);
        void Failed(QString error);

    private:
        struct Job {
            QString chat;
            QString id;
            QString peer;
            bool outgoing;
            std::stop_source stop;

            auto Tag() const -> QString;
        };

        struct Incoming {
            std::shared_ptr<Job> job;
            wire::CipherSettings settings;
            SessionKeyPtr key;
            api::TransferReader reader;
            api::EncryptedData data;
            std::chrono::steady_clock::time_point updated;
        };

        using JobPtr = std::shared_ptr<Job>;

        auto StartNext() -> void;
        auto Expire() -> void;
        auto Update(const JobPtr &job, const QString &stage, double value) -> void;
        auto Report(const JobPtr &job, const QString &stage) -> Crypto::Progress;
        auto Finish(const JobPtr &job, Message message, QString error) -> void;

        QThreadPool workers_;
        QTimer timer_;
        JobPtr upload_;
        JobPtr download_;
        std::list<Incoming> incoming_;
        QMap<QString, QVariant> progress_;
    };

} // namespace krypton::client
