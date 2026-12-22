#ifndef KRYPTON_CLIENT_SESSION_WORKER_H
#define KRYPTON_CLIENT_SESSION_WORKER_H

#include <QThread>

#include <functional>
#include <memory>


namespace krypton::client::services {

    class SessionService;

}


namespace krypton::client::ui {

    class SessionWorker : public QObject {
        Q_OBJECT

    public:
        explicit SessionWorker(
            std::unique_ptr<services::SessionService> session
        );

    public:
        ~SessionWorker() override;

    public:
        auto Session() const -> services::SessionService *;

        auto Busy() const -> bool;

        auto Execute(
            std::function<void(services::SessionService &)> command
        ) -> void;

    Q_SIGNALS:
        void BusyChanged();

        void ErrorOccurred(
            QString message
        );

    private:
        QThread thread_;
        services::SessionService *session_;
        bool busy_ = false;
    };

} // namespace krypton::client::ui

#endif //KRYPTON_CLIENT_SESSION_WORKER_H
