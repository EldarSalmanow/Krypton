#include <krypton/services/chat_service.h>

#include <krypton/api/protocol.h>

#include <krypton/core/math/number_theory.h>

#include <krypton/repositories/chat_repository.h>
#include <krypton/server/error.h>

#include <spdlog/spdlog.h>


namespace krypton::server::services {

    namespace {

        auto CipherQueueName(std::string_view user_id) -> std::string {
            return "krypton.v1.cipher." + std::string(user_id);
        }

    } // namespace

    ChatService::ChatService(
        std::shared_ptr<repositories::ChatRepository> chats,
        std::shared_ptr<events::IMessageBroker> broker,
        std::shared_ptr<events::EventSubscriptions> events
    ) : chats_(std::move(chats)),
        broker_(std::move(broker)),
        events_(std::move(events)) {}

    auto ChatService::Create(
        const User &user,
        const std::string &peer_id,
        const api::v1::CipherSettings &cipher
    ) -> ChatRoom {
        if (!api::IsValidUUID(peer_id) || !api::IsValidCipherSettings(cipher)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid peer ID or cipher settings");
        }

        auto room = chats_->Create(user, peer_id, cipher);

        events_->ChatChanged(peer_id, room.id, api::v1::ChatEvent::CHAT_CREATED);

        return room;
    }

    auto ChatService::Delete(
        const User &user,
        const std::string &chat_id
    ) -> void {
        if (!api::IsValidUUID(chat_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid chat ID");
        }

        if (const auto peer_id = chats_->Close(user, chat_id)) {
            events_->ChatChanged(*peer_id, chat_id, api::v1::ChatEvent::CHAT_DELETED);
        }
    }

    auto ChatService::SetConnected(
        const Session &session,
        const std::string &chat_id,
        PresenceChange change
    ) -> void {
        if (!api::IsValidUUID(chat_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid chat ID");
        }

        const auto room = chats_->SetConnected(session, chat_id, change);

        if (!room) {
            return;
        }

        const auto &peer = room->Other(session.user.id);

        if (change != PresenceChange::Join) {
            events_->ChatChanged(peer.user.id, chat_id, api::v1::ChatEvent::PEER_LEFT);
        } else if (!peer.connection_id.empty()) {
            events_->ChatChanged(peer.user.id, chat_id, api::v1::ChatEvent::PEER_JOINED);
        }
    }

    auto ChatService::List(
        const User &user
    ) -> std::vector<ChatRoom> {
        return chats_->List(user);
    }

    auto ChatService::ConnectedChat(
        const User &user,
        const std::string &chat_id
    ) -> ChatRoom {
        if (!api::IsValidUUID(chat_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid chat ID");
        }

        auto room = chats_->Find(user, chat_id);

        if (!room) {
            throw Error(ErrorCode::NotFound, "Chat not found");
        }

        if (!room->IsConnected(user.id) || room->Other(user.id).connection_id.empty()) {
            throw Error(ErrorCode::FailedPrecondition, "Both participants must be connected to the chat");
        }

        return std::move(*room);
    }

    auto ChatService::SendPublicKey(
        const Session &session,
        const std::string &chat_id,
        const std::string &public_key
    ) -> void {
        const auto room = ConnectedChat(session.user, chat_id);
        if (public_key.size() != api::CHAT_DH_PUBLIC_KEY_BYTES) {
            throw Error(ErrorCode::InvalidArgument, "Invalid Diffie-Hellman public key size");
        }
        static const core::BigInt prime(api::CHAT_DH_PRIME);
        const auto key = core::math::DecodeBigEndian({
            reinterpret_cast<const std::uint8_t *>(public_key.data()), public_key.size()
        });
        if (key <= 1 || key >= prime - 1 || core::math::JacobiSymbol(key, prime) != 1) {
            throw Error(ErrorCode::InvalidArgument, "Invalid Diffie-Hellman public key");
        }

        const auto &sender = room.Participant(session.user.id);
        const auto &recipient = room.Other(session.user.id);

        api::v1::ServerEvent event;
        auto *reply = event.mutable_dh_key();
        reply->set_chat_id(chat_id);
        reply->set_public_key(public_key);

        if (!events_->Send(recipient.user.id, {
            .message = std::move(event),
            .sender_connection_id = sender.connection_id,
            .recipient_connection_id = recipient.connection_id
        })) {
            throw Error(ErrorCode::FailedPrecondition, "Peer must open an event stream for key exchange");
        }
    }

    auto ChatService::OpenUpload(
        const Session &session,
        const api::v1::CipherFragment &first
    ) -> CipherUpload {
        if (!api::IsValidUUID(first.transfer_id())) {
            throw Error(ErrorCode::InvalidArgument, "Invalid transfer ID");
        }

        auto room = ConnectedChat(session.user, first.chat_id());

        api::TransferSequence sequence(first, api::ExpectedIvSize(room.cipher));

        auto producer = broker_->OpenProducer(CipherQueueName(room.Other(session.user.id).user.id));

        return {
            *chats_,
            std::move(room),
            session.user,
            std::move(sequence),
            std::move(producer)
        };
    }

    auto ChatService::Subscribe(
        const User &user
    ) -> UserEventStream {
        return {
            chats_,
            events_->Subscribe(user.id),
            broker_->OpenConsumer(CipherQueueName(user.id))
        };
    }

    CipherUpload::CipherUpload(
        repositories::ChatRepository &chats,
        ChatRoom room,
        User sender,
        api::TransferSequence sequence,
        std::unique_ptr<events::IMessageProducer> producer
    ) : chats_(chats),
        room_(std::move(room)),
        sender_(std::move(sender)),
        sequence_(std::move(sequence)),
        producer_(std::move(producer)) {}

    CipherUpload::~CipherUpload() {
        if (published_ && !finished_) {
            try {
                Publish(sequence_.MakeTerminal(api::v1::TRANSFER_ABORTED));
            } catch (const std::exception &error) {
                spdlog::warn("Could not report an interrupted cipher transfer: {}", error.what());
            }
        }
    }

    auto CipherUpload::CheckConnections() const -> void {
        const auto room = chats_.Find(sender_, room_.id);

        if (!room || !room->IsConnected(sender_.id) ||
            room->Participant(sender_.id).connection_id != room_.Participant(sender_.id).connection_id ||
            room->Other(sender_.id).connection_id != room_.Other(sender_.id).connection_id) {

            throw Error(ErrorCode::FailedPrecondition, "Chat connection changed during upload");
        }
    }

    auto CipherUpload::Publish(
        const api::v1::CipherFragment &fragment
    ) -> void {
        producer_->Publish({
            .payload = fragment.SerializeAsString(),
            .correlation_id = room_.Other(sender_.id).connection_id
        });
    }

    auto CipherUpload::Push(
        const api::v1::CipherFragment &fragment
    ) -> void {
        if (published_) {
            CheckConnections();
        }

        auto next = sequence_;

        if (fragment.state() != api::v1::TRANSFER_DATA || !next.Push(fragment)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid upload fragment");
        }

        Publish(fragment);

        sequence_ = std::move(next);
        published_ = true;
    }

    auto CipherUpload::Finish() -> void {
        CheckConnections();

        if (!sequence_.HasAllChunks()) {
            throw Error(ErrorCode::InvalidArgument, "Cipher transfer ended before all chunks arrived");
        }

        Publish(sequence_.MakeTerminal(api::v1::TRANSFER_COMPLETED));

        finished_ = true;
    }

    UserEventStream::UserEventStream(
        std::shared_ptr<repositories::ChatRepository> chats,
        std::shared_ptr<events::EventQueue> control,
        std::unique_ptr<events::IMessageConsumer> consumer
    ) : chats_(std::move(chats)),
        control_(std::move(control)),
        consumer_(std::move(consumer)) {}

    auto UserEventStream::Next(
        const Session &session,
        std::chrono::milliseconds timeout
    ) -> std::optional<api::v1::ServerEvent> {
        while (auto ctrl = control_->Next()) {
            if (CanDeliverControl(session, *ctrl)) {
                return std::move(ctrl->message);
            }
        }

        const auto delivery = consumer_->Poll(timeout);
        if (!delivery) {
            return std::nullopt;
        }

        api::v1::CipherFragment fragment;
        if (delivery->message.correlation_id.empty() ||
            !fragment.ParseFromString(delivery->message.payload) ||
            !api::v1::TransferState_IsValid(fragment.state())) {
            spdlog::warn("Dropping malformed RabbitMQ cipher fragment");

            consumer_->Reject(delivery->tag);

            return std::nullopt;
        }

        if (!CanDeliverFragment(session, fragment, delivery->message.correlation_id)) {
            consumer_->Ack(delivery->tag);

            return std::nullopt;
        }

        pending_ack_tag_ = delivery->tag;

        api::v1::ServerEvent event;
        *event.mutable_cipher_fragment() = std::move(fragment);

        return event;
    }

    auto UserEventStream::Ack() -> void {
        if (pending_ack_tag_) {
            consumer_->Ack(*pending_ack_tag_);

            pending_ack_tag_.reset();
        }
    }

    auto UserEventStream::CanDeliverControl(
        const Session &session,
        const events::ControlEvent &event
    ) const -> bool {
        if (!event.message.has_dh_key()) {
            return true;
        }

        const auto room = chats_->Find(session.user, event.message.dh_key().chat_id());

        return room && room->IsConnected(session) &&
               room->Participant(session.user.id).connection_id == event.recipient_connection_id &&
               room->Other(session.user.id).connection_id == event.sender_connection_id;
    }

    auto UserEventStream::CanDeliverFragment(
        const Session &session,
        const api::v1::CipherFragment &fragment,
        const std::string &connection_id
    ) const -> bool {
        if (!api::IsValidUUID(fragment.chat_id())) {
            return false;
        }

        const auto room = chats_->Find(session.user, fragment.chat_id());

        return room && room->IsConnected(session) &&
               room->Participant(session.user.id).connection_id == connection_id;
    }

} // namespace krypton::server::services
