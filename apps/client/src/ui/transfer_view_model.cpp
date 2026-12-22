#include <krypton/client/ui/transfer_view_model.h>

#include <krypton/client/services/session_service.h>
#include <krypton/client/ui/session_worker.h>


namespace krypton::client::ui {

    TransferViewModel::TransferViewModel(
        SessionWorker &worker
    ) {
        connect(worker.Session(), &services::SessionService::TransfersChanged, this, &TransferViewModel::OnTransfersChanged);
        connect(this, &TransferViewModel::CancelRequested, worker.Session(), &services::SessionService::CancelTransfer);
    }

    auto TransferViewModel::Items() const -> QVariantList {
        return items_;
    }

    auto TransferViewModel::Sending() const -> bool {
        return sending_;
    }

    auto TransferViewModel::StageName(
        TransferStage stage
    ) -> QString {
        switch (stage) {
            case TransferStage::Reading: return tr("Чтение файла");
            case TransferStage::Encrypting: return tr("Шифрование");
            case TransferStage::Uploading: return tr("Отправка");
            case TransferStage::Receiving: return tr("Получение");
            case TransferStage::WaitingForKey: return tr("Ожидание ключа");
            case TransferStage::Queued: return tr("В очереди");
            case TransferStage::Decrypting: return tr("Расшифрование");
        }

        return {};
    }

    auto TransferViewModel::OnTransfersChanged(
        const std::vector<TransferSummary> &rows
    ) -> void {
        items_.clear();

        sending_ = false;

        for (const auto &[id, peer, stage, value] : rows) {
            items_.append(QVariantMap{
                {"id", QVariant::fromValue(id)},
                {"peer", QString::fromStdString(peer)},
                {"stage", StageName(stage)},
                {"progress", value}
            });

            sending_ = sending_ || id.outgoing;
        }

        Q_EMIT transfersChanged();
    }

    void TransferViewModel::cancel(
        const QVariant &id
    ) {
        if (id.canConvert<TransferId>()) {
            Q_EMIT CancelRequested(id.value<TransferId>());
        }
    }

} // namespace krypton::client::ui
