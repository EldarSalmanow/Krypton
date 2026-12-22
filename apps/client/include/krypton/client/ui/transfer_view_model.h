#ifndef KRYPTON_CLIENT_TRANSFER_VIEW_MODEL_H
#define KRYPTON_CLIENT_TRANSFER_VIEW_MODEL_H

#include <krypton/client/domain/transfer.h>

#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <QVariantList>

#include <vector>


namespace krypton::client::ui {

    class SessionWorker;

    class TransferViewModel : public QObject {
        Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("Created by the application")

        Q_PROPERTY(QVariantList items READ Items NOTIFY transfersChanged)
        Q_PROPERTY(bool sending READ Sending NOTIFY transfersChanged)

    public:
        explicit TransferViewModel(
            SessionWorker &worker
        );

    public:
        auto Items() const -> QVariantList;

        auto Sending() const -> bool;

        Q_INVOKABLE void cancel(
            const QVariant &id
        );

    Q_SIGNALS:
        void transfersChanged();

        void CancelRequested(
            TransferId id
        );

    private:
        static auto StageName(
            TransferStage stage
        ) -> QString;

        auto OnTransfersChanged(
            const std::vector<TransferSummary> &rows
        ) -> void;

    private:
        QVariantList items_;
        bool sending_ = false;
    };

} // namespace krypton::client::ui

#endif //KRYPTON_CLIENT_TRANSFER_VIEW_MODEL_H
