#include <krypton/services/transfer_service.h>

#include <krypton/api/cipher.h>
#include <krypton/api/transfer.h>
#include <krypton/api/validation.h>

#include <krypton/server/error.h>

#include <spdlog/spdlog.h>

#include <chrono>
#include <optional>


namespace krypton::server::services {

    namespace {

        using namespace std::chrono_literals;

        constexpr auto kPollTimeout = 200ms;
        constexpr auto kConnectionCheckInterval = 2s;

        auto QueueName(
            const std::string &user_id
        ) -> std::string {
            return "krypton.v1.transfer." + user_id;
        }

        auto Publish(
            messaging::IMessageProducer &producer,
            const api::v1::Fragment &fragment,
            const std::string &connection_id
        ) -> void {
            producer.Publish({
                .payload = fragment.SerializeAsString(),
                .correlation_id = connection_id
            });
        }

        auto TryAbort(
            messaging::IMessageProducer &producer,
            const api::TransferReader &reader,
            const std::string &connection_id
        ) noexcept -> void {
            try {
                api::v1::Fragment abort;
                abort.set_chat_id(reader.ChatId());
                abort.set_transfer_id(reader.Id());
                abort.set_type(api::v1::ABORT);

                Publish(producer, abort, connection_id);
            } catch (...) {
                spdlog::warn("Could not report interrupted transfer {}", reader.Id());
            }
        }

        auto ParseFragment(
            const messaging::BrokerMessage &message
        ) -> std::optional<api::v1::Fragment> {
            api::v1::Fragment fragment;

            if (message.correlation_id.empty() || !fragment.ParseFromString(message.payload) ||
                !api::IsValidUUID(fragment.chat_id()) || !api::IsValidUUID(fragment.transfer_id()) ||
                !api::v1::FragmentType_IsValid(fragment.type())) {
                return std::nullopt;
            }

            return fragment;
        }

    } // namespace

    TransferService::TransferService(
        std::shared_ptr<repositories::ChatRepository> chats,
        std::shared_ptr<messaging::IMessageBroker> broker
    ) : chats_(std::move(chats)),
        broker_(std::move(broker)) {}

    auto TransferService::Upload(
        const Session &session,
        const FragmentReader &read
    ) -> void {
        api::v1::Fragment fragment;

        if (!read(fragment)) {
            throw Error(ErrorCode::InvalidArgument, "Transfer stream is empty");
        }

        const auto room = chats_->RequireConnected(session.user, fragment.chat_id());
        const auto &peer = room.Other(session.user.id);

        api::TransferReader reader(api::IvSize(room.cipher));

        reader.Read(fragment);

        const auto producer = broker_->OpenProducer(QueueName(peer.user.id));
        auto next_check = std::chrono::steady_clock::now() + kConnectionCheckInterval;

        try {
            while (!reader.IsComplete()) {
                if (const auto now = std::chrono::steady_clock::now(); now >= next_check) {
                    VerifyConnections(session.user, room);

                    next_check = now + kConnectionCheckInterval;
                }

                Publish(*producer, fragment, peer.connection_id);

                if (!read(fragment)) {
                    throw Error(ErrorCode::InvalidArgument, "Incomplete transfer");
                }

                reader.Read(fragment);
            }

            api::v1::Fragment extra;

            if (read(extra)) {
                throw Error(ErrorCode::InvalidArgument, "Unexpected fragment after transfer");
            }

            VerifyConnections(session.user, room);

            Publish(*producer, fragment, peer.connection_id);
        } catch (...) {
            if (reader.Total() > 1) {
                TryAbort(*producer, reader, peer.connection_id);
            }

            throw;
        }
    }

    auto TransferService::Receive(
        const Session &session,
        const std::function<void()> &on_ready,
        const SessionChecker &check_session,
        const FragmentWriter &write
    ) -> void {
        const auto consumer = broker_->OpenConsumer(QueueName(session.user.id));

        on_ready();

        while (true) {
            const auto delivery = consumer->Poll(kPollTimeout);

            check_session(delivery.has_value());

            if (!delivery) {
                continue;
            }

            const auto tag = delivery->delivery_tag;
            const auto &message = delivery->message;

            const auto fragment = ParseFragment(message);

            if (!fragment) {
                spdlog::warn("Dropping malformed RabbitMQ fragment");

                consumer->Discard(tag);

                continue;
            }

            if (!CanDeliver(session.user, fragment->chat_id(), message.correlation_id)) {
                consumer->Ack(tag);

                continue;
            }

            if (!write(*fragment)) {
                consumer->Requeue(tag);

                return;
            }

            consumer->Ack(tag);
        }
    }

    auto TransferService::VerifyConnections(
        const User &user,
        const ChatRoom &room
    ) const -> void {
        const auto current = chats_->Find(user, room.id);
        const auto &sender = room.Participant(user.id);
        const auto &recipient = room.Other(user.id);

        if (!current || !current->MatchesConnections(user.id, sender.connection_id, recipient.connection_id)) {
            throw Error(ErrorCode::FailedPrecondition, "Chat connection changed during upload");
        }
    }

    auto TransferService::CanDeliver(
        const User &user,
        const std::string &chat_id,
        const std::string &connection_id
    ) const -> bool {
        const auto room = chats_->Find(user, chat_id);

        return room && room->HasConnection(user.id, connection_id);
    }

} // namespace krypton::server::services
