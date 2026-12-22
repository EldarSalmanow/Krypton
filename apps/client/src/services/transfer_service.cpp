#include <krypton/client/services/transfer_service.h>

#include <krypton/api/cipher.h>
#include <krypton/client/domain/message_cipher.h>
#include <krypton/client/network/grpc_client.h>

#include <QFile>
#include <QFileInfo>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>


namespace krypton::client::services {

    namespace {

        constexpr int kProgressIntervalMs = 50;

        auto Outgoing(
            const Chat &chat,
            TransferStage stage
        ) -> TransferSummary {
            return {
                .id = {
                    .chat_id = chat.Id(),
                    .value = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(),
                    .outgoing = true
                },
                .peer = chat.Info().peer_login(),
                .stage = stage
            };
        }

        auto ReadFile(
            const std::filesystem::path &path,
            std::stop_token stop
        ) -> Result<Message> {
            QFile input(path);

            if (!input.open(QIODevice::ReadOnly)) {
                return Fail(ErrorCode::Storage, input.errorString().toStdString());
            }

            const auto size = input.size();

            if (size < 0 || size > static_cast<qint64>(api::MAX_FILE_SIZE)) {
                return Fail(ErrorCode::Storage, "Файл больше 64 МиБ");
            }

            std::vector<std::uint8_t> data;
            data.reserve(size);

            while (!input.atEnd()) {
                if (stop.stop_requested()) {
                    return Fail(ErrorCode::Cancelled, "Передача отменена");
                }

                const auto chunk = input.read(api::FRAGMENT_SIZE);

                if (input.error() != QFile::NoError || (chunk.isEmpty() && !input.atEnd())) {
                    return Fail(ErrorCode::Storage, input.errorString().toStdString());
                }
                data.insert(data.end(), chunk.begin(), chunk.end());

                if (data.size() > api::MAX_FILE_SIZE) {
                    return Fail(ErrorCode::Storage, "Файл больше 64 МиБ");
                }
            }

            return Message::FromFile(QFileInfo(input).fileName().toStdString(), std::move(data));
        }

        auto Upload(
            network::GrpcClient &grpc,
            const TransferId &id,
            const MessageCipher &cipher,
            Message message,
            std::stop_token stop,
            const TransferWorker::Progress &progress
        ) -> Result<Message> {
            auto data = cipher.Encrypt(message, [&] (double value) {
                progress(TransferStage::Encrypting, value);
            }, stop);

            if (!data) {
                return tl::make_unexpected(data.error());
            }

            progress(TransferStage::Uploading, 0);
            auto sent = grpc.Upload(id.chat_id, id.value, *data, [&] (double value) {
                progress(TransferStage::Uploading, value);
            }, stop);

            if (!sent) {
                return tl::make_unexpected(sent.error());
            }

            return std::move(message);
        }

    } // namespace

    /*
     * TransferWorker
     */

    TransferWorker::TransferWorker() {
        connect(&watcher_, &QFutureWatcherBase::finished, this, &TransferWorker::OnFinished);
    }

    TransferWorker::~TransferWorker() {
        if (current_) {
            stop_.request_stop();
            watcher_.waitForFinished();
        }
    }

    auto TransferWorker::IsBusy() const -> bool {
        return current_.has_value();
    }

    auto TransferWorker::Transfers() const -> std::vector<TransferSummary> {
        if (current_) {
            return {*current_};
        }

        return {};
    }

    auto TransferWorker::Start(
        TransferSummary transfer,
        Operation operation
    ) -> void {
        current_ = std::move(transfer);
        stop_ = std::stop_source{};
        const auto stop = stop_.get_token();

        Progress progress = [this, stop, timer = QElapsedTimer{}] (TransferStage stage, double value) mutable {
            if (value > 0 && value < 1 && timer.isValid() && timer.elapsed() < kProgressIntervalMs) {
                return;
            }

            timer.start();
            QMetaObject::invokeMethod(this, [this, stop, stage, value] {
                if (!current_ || stop.stop_requested() || stop != stop_.get_token()) {
                    return;
                }

                current_->stage = stage;
                current_->progress = value;
                Q_EMIT ProgressChanged();
            }, Qt::QueuedConnection);
        };

        watcher_.setFuture(QtConcurrent::run([stop, progress, operation = std::move(operation)] {
            try {
                auto result = operation(stop, progress);

                if (result && result->IsFile() && !stop.stop_requested()) {
                    result->GeneratePreview();
                }

                return result;
            } catch (const std::exception &error) {
                return Result<Message>(Fail(ErrorCode::Internal, error.what()));
            }
        }));

        Q_EMIT ProgressChanged();
    }

    auto TransferWorker::OnFinished() -> void {
        if (!current_ || !watcher_.isFinished()) {
            return;
        }

        const auto id = current_->id;
        const bool cancelled = stop_.stop_requested();
        auto result = watcher_.future().takeResult();
        current_.reset();

        // Сервер мог подтвердить отправку до обработки отмены.
        if (result && (id.outgoing || !cancelled)) {
            Q_EMIT Completed(id, *result);
        } else if (!result && !cancelled) {
            Q_EMIT Failed(result.error());
        }

        Q_EMIT ProgressChanged();
    }

    auto TransferWorker::Cancel(
        const TransferId &id
    ) -> void {
        if (current_ && current_->id == id) {
            stop_.request_stop();
        }
    }

    auto TransferWorker::CancelAll(
        const std::string &chat_id
    ) -> void {
        if (current_ && current_->id.chat_id == chat_id) {
            stop_.request_stop();
        }
    }

    auto TransferWorker::Stop() -> void {
        if (current_) {
            stop_.request_stop();
            watcher_.waitForFinished();
            OnFinished();
        }
    }

    /*
     * MessageSender
     */

    MessageSender::MessageSender(
        network::GrpcClient &grpc
    ) : grpc_(grpc) {}

    auto MessageSender::CheckReady(
        const Chat &chat
    ) const -> Result<> {
        if (IsBusy()) {
            return Fail(ErrorCode::NotReady, "Дождитесь завершения отправки");
        }

        if (!chat.IsReady()) {
            return Fail(ErrorCode::NotReady, "Сеансовый ключ ещё не согласован");
        }

        return {};
    }

    auto MessageSender::SendText(
        const Chat &chat,
        const std::string &text
    ) -> Result<> {
        if (auto ready = CheckReady(chat); !ready) {
            return ready;
        }

        const auto transfer = Outgoing(chat, TransferStage::Encrypting);
        const MessageCipher cipher(chat.Info().cipher(), chat.Key());

        Start(transfer, [&grpc = grpc_, id = transfer.id, cipher, text] (std::stop_token stop, const Progress &progress) {
            return Upload(grpc, id, cipher, Message::FromText(text), stop, progress);
        });

        return {};
    }

    auto MessageSender::SendFile(
        const Chat &chat,
        const std::filesystem::path &path
    ) -> Result<> {
        if (auto ready = CheckReady(chat); !ready) {
            return ready;
        }

        const auto transfer = Outgoing(chat, TransferStage::Reading);
        const MessageCipher cipher(chat.Info().cipher(), chat.Key());

        Start(transfer, [&grpc = grpc_, id = transfer.id, cipher, path] (std::stop_token stop, const Progress &progress) {
            auto file = ReadFile(path, stop);

            if (!file) {
                return file;
            }

            return Upload(grpc, id, cipher, std::move(*file), stop, progress);
        });

        return {};
    }

    /*
     * MessageReceiver
     */

    MessageReceiver::MessageReceiver(
        TransferConfig config
    ) : config_(config) {
        connect(&timer_, &QTimer::timeout, this, &MessageReceiver::RemoveExpired);
    }

    auto MessageReceiver::PendingMessage::IsReady() const -> bool {
        return reader.IsComplete() && key;
    }

    auto MessageReceiver::PendingMessage::Status() const -> TransferSummary {
        auto stage = TransferStage::Receiving;

        if (reader.IsComplete()) {
            stage = key ? TransferStage::Queued : TransferStage::WaitingForKey;
        }

        return {id, peer, stage, reader.Progress()};
    }

    auto MessageReceiver::Transfers() const -> std::vector<TransferSummary> {
        auto transfers = TransferWorker::Transfers();

        for (const auto &message : pending_) {
            transfers.push_back(message.Status());
        }

        return transfers;
    }

    auto MessageReceiver::ReceiveFragment(
        const Chat &chat,
        const api::v1::Fragment &fragment
    ) -> Result<> {
        if (fragment.chat_id() != chat.Id() || !chat.IsConnected()) {
            return Fail(ErrorCode::NotReady, "Чат недоступен");
        }

        const TransferId id{chat.Id(), fragment.transfer_id(), false};

        if (fragment.type() == api::v1::ABORT) {
            Cancel(id);
            return {};
        }

        auto entry = std::ranges::find(pending_, id, &PendingMessage::id);

        if (entry == pending_.end()) {
            // Оставшиеся после отмены фрагменты пропускаем.
            if (fragment.index() != 0) {
                return {};
            }

            if (pending_.size() >= config_.max_incoming) {
                return Fail(ErrorCode::NotReady, "Слишком много незавершённых передач");
            }

            const auto &settings = chat.Info().cipher();

            if (!api::IsValidCipherSettings(settings)) {
                return Fail(ErrorCode::InvalidArgument, "Некорректные настройки шифрования");
            }

            entry = pending_.insert(pending_.end(), PendingMessage{
                .id = id,
                .peer = chat.Info().peer_login(),
                .settings = settings,
                .key = chat.Key(),
                .reader = api::TransferReader(api::IvSize(settings)),
                .data = {},
                .updated = {}
            });
        }

        auto result = TryInvoke([&] { entry->reader.Read(fragment, entry->data); });

        if (!result) {
            pending_.erase(entry);
            Q_EMIT ProgressChanged();

            return result;
        }

        entry->updated = std::chrono::steady_clock::now();

        if (!timer_.isActive()) {
            timer_.start(std::min(config_.timeout, std::chrono::seconds(5)));
        }

        if (entry->IsReady() && !IsBusy()) {
            DecryptNext();
        } else if (fragment.index() == 0 || entry->reader.IsComplete() || progress_timer_.hasExpired(kProgressIntervalMs)) {
            progress_timer_.start();
            Q_EMIT ProgressChanged();
        }

        return {};
    }

    auto MessageReceiver::OnChatReady(
        const Chat &chat
    ) -> void {
        if (!chat.IsReady() || pending_.empty()) {
            return;
        }

        for (auto &message : pending_) {
            if (message.id.chat_id == chat.Id()) {
                message.key = chat.Key();
            }
        }

        DecryptNext();
        Q_EMIT ProgressChanged();
    }

    auto MessageReceiver::DecryptNext() -> void {
        if (IsBusy()) {
            return;
        }

        const auto entry = std::ranges::find_if(pending_, &PendingMessage::IsReady);

        if (entry == pending_.end()) {
            return;
        }

        TransferSummary transfer{entry->id, entry->peer, TransferStage::Decrypting};
        MessageCipher cipher(entry->settings, entry->key);
        auto data = std::move(entry->data);
        pending_.erase(entry);

        Start(std::move(transfer), [cipher, data = std::move(data)] (std::stop_token stop, const Progress &progress) mutable {
            return cipher.Decrypt(std::move(data), [&] (double value) {
                progress(TransferStage::Decrypting, value);
            }, stop);
        });
    }

    auto MessageReceiver::OnFinished() -> void {
        TransferWorker::OnFinished();
        DecryptNext();
    }

    auto MessageReceiver::Cancel(
        const TransferId &id
    ) -> void {
        TransferWorker::Cancel(id);

        if (pending_.remove_if([&] (const PendingMessage &message) { return message.id == id; })) {
            Q_EMIT ProgressChanged();
        }
    }

    auto MessageReceiver::CancelAll(
        const std::string &chat_id
    ) -> void {
        TransferWorker::CancelAll(chat_id);

        if (pending_.remove_if([&] (const PendingMessage &message) { return message.id.chat_id == chat_id; })) {
            Q_EMIT ProgressChanged();
        }
    }

    auto MessageReceiver::RemoveExpired() -> void {
        const auto now = std::chrono::steady_clock::now();

        const auto expired = pending_.remove_if([&] (const PendingMessage &message) {
            return !message.IsReady() && now - message.updated >= config_.timeout;
        });

        if (expired) {
            Q_EMIT ProgressChanged();
            Q_EMIT Failed(Error{ErrorCode::Unavailable, "Истекло время ожидания передачи"});
        }

        if (pending_.empty()) {
            timer_.stop();
        }
    }

    auto MessageReceiver::Stop() -> void {
        timer_.stop();
        const bool had_pending = !pending_.empty();
        pending_.clear();

        if (IsBusy()) {
            TransferWorker::Stop();
        } else if (had_pending) {
            Q_EMIT ProgressChanged();
        }
    }

    /*
     * TransferService
     */

    TransferService::TransferService(
        network::GrpcClient &grpc,
        TransferConfig config
    ) : sender_(grpc), receiver_(config) {
        TransferWorker *workers[] = {&sender_, &receiver_};

        for (auto *worker : workers) {
            connect(worker, &TransferWorker::ProgressChanged, this, &TransferService::PublishTransfers);
            connect(worker, &TransferWorker::Completed, this, &TransferService::TransferCompleted);
            connect(worker, &TransferWorker::Failed, this, &TransferService::ErrorOccurred);
        }
    }

    auto TransferService::Sender() -> MessageSender & {
        return sender_;
    }

    auto TransferService::Receiver() -> MessageReceiver & {
        return receiver_;
    }

    auto TransferService::Cancel(
        const TransferId &id
    ) -> void {
        if (id.outgoing) {
            sender_.Cancel(id);
        } else {
            receiver_.Cancel(id);
        }
    }

    auto TransferService::CancelAll(
        const std::string &chat_id
    ) -> void {
        sender_.CancelAll(chat_id);
        receiver_.CancelAll(chat_id);
    }

    auto TransferService::Stop() -> void {
        sender_.Stop();
        receiver_.Stop();
    }

    auto TransferService::PublishTransfers() -> void {
        auto transfers = sender_.Transfers();
        auto incoming = receiver_.Transfers();
        transfers.insert(transfers.end(), incoming.begin(), incoming.end());

        Q_EMIT TransfersChanged(std::move(transfers));
    }

} // namespace krypton::client::services
