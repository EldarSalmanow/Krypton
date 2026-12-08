#include <krypton/services/chat_service.h>

#include <krypton/core/asymmetric/diffie_hellman.h>
#include <krypton/repositories/chat_repository.h>
#include <krypton/server/error.h>
#include <krypton/server/validation.h>

#include <spdlog/spdlog.h>


namespace krypton::server::services {

    namespace {

        auto CipherQueueName(std::string_view user_id) -> std::string {
            return "krypton.cipher." + std::string(user_id);
        }

    } // namespace

    ChatService::ChatService(
        std::shared_ptr<repositories::ChatRepository> chats,
        std::shared_ptr<events::IMessageBroker> broker,
        std::shared_ptr<events::EventSubscriptions> events
    ) : chats_(std::move(chats)), broker_(std::move(broker)), events_(std::move(events)) {}

    auto ChatService::Create(const User &user, const std::string &peer_id, core::CipherSettings cipher) -> ChatRoom {
        RequireUuid(peer_id);
        auto room = chats_->Create(user, peer_id, cipher);
        events_->ChatChanged(peer_id, room.id, api::v1::ChatLifecycleEvent::CHAT_CREATED);
        return room;
    }

    auto ChatService::Close(const User &user, const std::string &chat_id) -> void {
        RequireUuid(chat_id);
        if (const auto room = chats_->Close(user, chat_id)) {
            events_->ChatChanged(room->Other(user.id).user.id, chat_id, api::v1::ChatLifecycleEvent::CHAT_CLOSED);
        }
    }

    auto ChatService::SetConnected(const Session &session, const std::string &chat_id, PresenceChange change) -> void {
        RequireUuid(chat_id);
        const auto room = chats_->SetConnected(session, chat_id, change);
        if (!room) {
            return;
        }
        const auto &peer = room->Other(session.user.id);
        if (change != PresenceChange::Join) {
            events_->ChatChanged(peer.user.id, chat_id, api::v1::ChatLifecycleEvent::PEER_LEFT);
        } else if (!peer.connection_id.empty()) {
            events_->ChatChanged(peer.user.id, chat_id, api::v1::ChatLifecycleEvent::PEER_JOINED);
        }
    }

    auto ChatService::List(const User &user) -> std::vector<ChatRoom> {
        return chats_->List(user);
    }

    auto ChatService::ConnectedChat(const Session &session, const std::string &chat_id) -> ChatRoom {
        RequireUuid(chat_id);
        auto room = chats_->Find(session.user, chat_id);
        if (!room) {
            throw Error(ErrorCode::NotFound, "Chat not found");
        }
        if (!room->IsConnected(session) || room->Other(session.user.id).connection_id.empty()) {
            throw Error(ErrorCode::FailedPrecondition, "Both participants must be connected to the chat");
        }
        return std::move(*room);
    }

    auto ChatService::RelayDh(const Session &session, const api::v1::DhPublicKey &packet) -> void {
        const auto room = ConnectedChat(session, packet.chat_id());
        const auto key = core::DiffieHellmanService::DecodePublicKey(packet.public_key());
        if (!core::DiffieHellmanService::IsValidPublicKey(core::DiffieHellmanService::ChatParameters(), key)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid Diffie-Hellman public key");
        }
        const auto &sender = room.Participant(session.user.id);
        const auto &recipient = room.Other(session.user.id);
        if (!events_->SendDhKey(recipient.user.id, packet, sender.connection_id, recipient.connection_id)) {
            throw Error(ErrorCode::FailedPrecondition, "Peer must open an event stream for key exchange");
        }
    }

    auto ChatService::OpenUpload(const Session &session, const api::v1::CipherFragment &first) -> CipherUpload {
        RequireUuid(first.transfer_id());
        auto room = ConnectedChat(session, first.chat_id());
        api::TransferSequence sequence(first, core::CipherIvSize(room.cipher));
        auto producer = broker_->OpenProducer(CipherQueueName(room.Other(session.user.id).user.id));
        chats_->ClaimTransfer(room.Participant(session.user.id).connection_id, first.transfer_id());
        return {std::move(room), session.user.id, std::move(sequence), std::move(producer)};
    }

    auto ChatService::Subscribe(const User &user) -> UserEventStream {
        return {
            chats_,
            events_->Subscribe(user.id),
            broker_->OpenConsumer(CipherQueueName(user.id))
        };
    }

    // =========================================================================
    // CipherUpload
    // =========================================================================

    CipherUpload::CipherUpload(
        ChatRoom room,
        std::string sender_id,
        api::TransferSequence sequence,
        std::unique_ptr<events::IMessageProducer> producer
    ) : room_(std::move(room)), sender_id_(std::move(sender_id)),
        sequence_(std::move(sequence)), producer_(std::move(producer)) {}

    CipherUpload::~CipherUpload() {
        if (published_ && !finished_) {
            try {
                Publish(sequence_.Terminal(api::v1::TRANSFER_ABORTED));
            } catch (const std::exception &error) {
                spdlog::warn("Could not report an interrupted cipher transfer: {}", error.what());
            }
        }
    }

    auto CipherUpload::RequireSameConnections(const ChatRoom &room) const -> void {
        if (room.Participant(sender_id_).connection_id != room_.Participant(sender_id_).connection_id ||
            room.Other(sender_id_).connection_id != room_.Other(sender_id_).connection_id) {
            throw Error(ErrorCode::FailedPrecondition, "Chat connection changed during upload");
        }
    }

    auto CipherUpload::Publish(const api::v1::CipherFragment &fragment) -> void {
        producer_->Publish({
            fragment.SerializeAsString(),
            room_.Other(sender_id_).connection_id
        });
    }

    auto CipherUpload::Push(const ChatRoom &room, const api::v1::CipherFragment &fragment) -> void {
        RequireSameConnections(room);
        auto next = sequence_;
        if (fragment.state() != api::v1::TRANSFER_DATA || !next.Push(fragment)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid upload fragment");
        }
        published_ = true;
        Publish(fragment);
        sequence_ = std::move(next);
    }

    auto CipherUpload::Finish(const ChatRoom &room) -> void {
        RequireSameConnections(room);
        if (!sequence_.HasAllChunks()) {
            throw Error(ErrorCode::InvalidArgument, "Cipher transfer ended before all chunks arrived");
        }
        Publish(sequence_.Terminal(api::v1::TRANSFER_COMPLETED));
        finished_ = true;
    }

    // =========================================================================
    // UserEventStream
    // =========================================================================

    UserEventStream::UserEventStream(
        std::shared_ptr<repositories::ChatRepository> chats,
        std::shared_ptr<events::EventQueue> control,
        std::unique_ptr<events::IMessageConsumer> consumer
    ) : chats_(std::move(chats)), control_(std::move(control)), consumer_(std::move(consumer)) {}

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
            consumer_->Reject(delivery->tag, false);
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

    auto UserEventStream::CanDeliverControl(const Session &session, const events::ControlEvent &event) const -> bool {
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
        if (!IsUuid(fragment.chat_id())) {
            return false;
        }
        const auto room = chats_->Find(session.user, fragment.chat_id());
        return room && room->IsConnected(session) &&
               room->Participant(session.user.id).connection_id == connection_id;
    }

} // namespace krypton::server::services
