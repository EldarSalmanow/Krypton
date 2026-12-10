#pragma once

#include <krypton/client/codec.h>
#include <krypton/client/keyring.h>

#include <QObject>
#include <QThreadPool>
#include <QVariantMap>

namespace krypton::client {

    class Gateway;

    class Transfers final : public QObject {
        Q_OBJECT

    public:
        struct Cipher {
            api::v1::CipherSettings settings;
            Keyring::Key key;
        };

        using Resolve = std::function<std::optional<Cipher>(const std::string &)>;

        explicit Transfers(Resolve resolve);
        ~Transfers() override;

        auto Upload() const -> QVariantMap;
        auto Download() const -> QVariantMap;
        auto Send(std::shared_ptr<Gateway> gateway, std::string chat, Cipher cipher,
                  Codec::Message message, QUrl file) -> void;
        auto Receive(const api::v1::CipherFragment &fragment) -> void;
        auto Resume() -> void;
        auto CancelUpload() -> void;
        auto CancelDownload() -> void;
        auto Forget(const std::string &chat) -> void;
        auto Clear() -> void;

    signals:
        void ProgressChanged();
        void Completed(QString chat, QString id, bool outgoing, Codec::Message message);
        void Failed(QString error);

    private:
        using Id = std::pair<std::string, std::string>;
        using Report = std::function<void(const QString &, double)>;
        using Task = std::function<Codec::Message(std::stop_token, const Report &)>;

        struct Job {
            Id id;
            bool outgoing;
            std::stop_source stop;
        };

        struct Incoming {
            api::FragmentAssembler assembler;
            std::uint64_t order;
        };

        auto Start(Id id, bool outgoing, QString stage, Task task) -> void;
        auto Active(bool outgoing) -> std::shared_ptr<Job> &;
        auto Progress(bool outgoing, const QString &stage = {}, double value = 0) -> void;
        auto Stop(std::shared_ptr<Job> &job) -> void;

        Resolve resolve_;
        QThreadPool workers_;
        std::shared_ptr<Job> upload_, download_;
        std::map<Id, Incoming> incoming_;
        std::uint64_t order_ = 0;
        QVariantMap upload_progress_, download_progress_;
    };

}
