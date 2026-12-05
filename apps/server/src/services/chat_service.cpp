#include <krypton/services/chat_service.h>

#include <krypton/core/mac_guffin_algorithm.h>
#include <krypton/core/rc6_algorithm.h>
#include <krypton/repositories/chat_repository.h>
#include <krypton/server/validation.h>

#include <spdlog/spdlog.h>


namespace krypton::server::services {

    namespace {
        constexpr std::size_t MAX_DH_BYTES = 1024;
        constexpr std::size_t MAX_FRAGMENT_BYTES = 1024 * 1024;

        auto ValidateCipher(
            CipherSettings cipher
        ) -> void {
            if (cipher.algorithm < CipherAlgorithm::MacGuffin || cipher.algorithm > CipherAlgorithm::RC6 ||
                cipher.mode < CipherMode::ECB || cipher.mode > CipherMode::RandomDelta ||
                cipher.padding < PaddingMode::Zeros || cipher.padding > PaddingMode::Iso10126) {
                throw Error(ErrorCode::InvalidArgument, "Unsupported cipher settings");
            }
        }

        auto IsActiveParticipant(
            const ChatRoom &room,
            const Session &session
        ) -> bool {
            return !room.closed && room.Participant(session.user.id).session_digest == session.token_digest;
        }

        auto IvSize(
            CipherSettings cipher
        ) -> std::size_t {
            if (cipher.mode == CipherMode::ECB) {
                return 0;
            }
            return cipher.algorithm == CipherAlgorithm::RC6
                ? core::RC6Algorithm{}.BlockSize()
                : core::MacGuffinAlgorithm{}.BlockSize();
        }
    } // namespace

    ChatService::ChatService(
        std::shared_ptr<repositories::ChatRepository> chats,
        std::shared_ptr<events::ICipherBroker> broker,
        std::shared_ptr<events::EventSubscriptions> events
    ) : chats_(std::move(chats)), broker_(std::move(broker)), events_(std::move(events)) {}

    auto ChatService::Create(
        const User &user,
        const std::string &peer_id,
        CipherSettings cipher
    ) -> ChatRoom {
        RequireUuid(peer_id);
        ValidateCipher(cipher);
        auto room = chats_->Create(user, peer_id, cipher);
        events_->Send(peer_id, events::ChatEvent{events::ChatEvent::Type::Created, room});
        return room;
    }

    auto ChatService::Close(
        const User &user,
        const std::string &chat_id
    ) -> void {
        RequireUuid(chat_id);
        const auto room = chats_->Close(user, chat_id);
        if (room) {
            events_->Send(room->Other(user.id).user.id, events::ChatEvent{events::ChatEvent::Type::Closed, *room});
        }
    }

    auto ChatService::SetConnected(
        const Session &session,
        const std::string &chat_id,
        bool connected
    ) -> void {
        RequireUuid(chat_id);
        const auto room = chats_->SetConnected(session, chat_id, connected);
        if (room) {
            const auto type = connected ? events::ChatEvent::Type::PeerJoined : events::ChatEvent::Type::PeerLeft;
            events_->Send(room->Other(session.user.id).user.id, events::ChatEvent{type, *room});
        }
    }

    auto ChatService::List(
        const User &user
    ) -> std::vector<ChatRoom> {
        return chats_->List(user);
    }

    auto ChatService::ConnectedChat(
        const Session &session,
        const std::string &chat_id
    ) -> ChatRoom {
        RequireUuid(chat_id);
        auto room = chats_->Find(session.user, chat_id);
        if (!room) {
            throw Error(ErrorCode::NotFound, "Chat not found");
        }
        if (!IsActiveParticipant(*room, session) || room->Other(session.user.id).connection_id.empty()) {
            throw Error(ErrorCode::FailedPrecondition, "Both participants must be connected to the chat");
        }
        return std::move(*room);
    }

    auto ChatService::RelayDh(
        const Session &session,
        DhHandshakePacket packet
    ) -> void {
        if (packet.public_key.empty() || packet.public_key.size() > MAX_DH_BYTES ||
            packet.p.size() > MAX_DH_BYTES || packet.g.size() > MAX_DH_BYTES || packet.p.empty() != packet.g.empty()) {
            throw Error(ErrorCode::InvalidArgument, "Invalid Diffie-Hellman payload");
        }
        const auto room = ConnectedChat(session, packet.chat_id);
        const auto &recipient = room.Other(session.user.id);
        if (!events_->Send(recipient.user.id, events::DhEvent{
            std::move(packet), room.Participant(session.user.id).connection_id, recipient.connection_id
        })) {
            throw Error(ErrorCode::FailedPrecondition, "Peer must open an event stream for key exchange");
        }
    }

    auto ChatService::OpenUpload(
        const Session &session,
        const CipherFragment &first
    ) -> CipherUpload {
        RequireUuid(first.transfer_id);
        if (first.state != TransferState::Data && first.state != TransferState::Aborted) {
            throw Error(ErrorCode::InvalidArgument, "Upload accepts only data and abort fragments");
        }
        if (first.chunk_index != 0 || first.total_chunks == 0) {
            throw Error(ErrorCode::InvalidArgument, "Transfer must start at chunk zero with a positive chunk count");
        }
        auto room = ConnectedChat(session, first.chat_id);
        auto publisher = broker_->OpenPublisher(room.Other(session.user.id).user.id);
        const auto &connection_id = room.Participant(session.user.id).connection_id;
        chats_->ClaimTransfer(connection_id, first.transfer_id);
        return CipherUpload(std::move(room), session.user.id, first, std::move(publisher));
    }

    auto ChatService::Subscribe(
        const User &user
    ) -> Subscription {
        return {events_->Subscribe(user.id), broker_->OpenConsumer(user.id)};
    }

    auto ChatService::CanDeliver(
        const Session &session,
        const events::Delivery &delivery
    ) -> bool {
        if (!IsUuid(delivery.fragment.chat_id)) {
            return false;
        }
        const auto room = chats_->Find(session.user, delivery.fragment.chat_id);
        return room && IsActiveParticipant(*room, session) &&
               room->Participant(session.user.id).connection_id == delivery.connection_id;
    }

    auto ChatService::CanDeliver(
        const Session &session,
        const events::DhEvent &event
    ) -> bool {
        const auto room = chats_->Find(session.user, event.packet.chat_id);
        return room && IsActiveParticipant(*room, session) &&
               room->Participant(session.user.id).connection_id == event.recipient_connection_id &&
               room->Other(session.user.id).connection_id == event.sender_connection_id;
    }

    CipherUpload::CipherUpload(
        ChatRoom room,
        std::string sender_id,
        const CipherFragment &first,
        std::unique_ptr<events::IPublisher> publisher
    ) : room_(std::move(room)), sender_id_(std::move(sender_id)), transfer_id_(first.transfer_id),
        total_chunks_(first.total_chunks), publisher_(std::move(publisher)) {}

    CipherUpload::~CipherUpload() {
        if (published_ && !finished_) {
            try {
                PublishTerminal(TransferState::Aborted);
            } catch (const std::exception &error) {
                spdlog::warn("Could not report an interrupted cipher transfer: {}", error.what());
            }
        }
    }

    auto CipherUpload::RequireSameConnections(
        const ChatRoom &room
    ) const -> void {
        if (room.Participant(sender_id_).connection_id != room_.Participant(sender_id_).connection_id ||
            room.Other(sender_id_).connection_id != room_.Other(sender_id_).connection_id) {
            throw Error(ErrorCode::FailedPrecondition, "Chat connection changed during upload");
        }
    }

    auto CipherUpload::Push(
        const ChatRoom &room,
        const CipherFragment &fragment
    ) -> void {
        RequireSameConnections(room);
        if (aborted_ || fragment.chat_id != room_.id || fragment.transfer_id != transfer_id_ ||
            fragment.total_chunks != total_chunks_ || fragment.chunk_index != next_chunk_) {
            throw Error(ErrorCode::InvalidArgument, "Unexpected transfer fragment");
        }

        if (fragment.state == TransferState::Aborted) {
            if (!fragment.ciphertext.empty() || !fragment.iv.empty()) {
                throw Error(ErrorCode::InvalidArgument, "Abort fragment must have an empty payload");
            }
            aborted_ = true;
            return;
        }

        if (fragment.state != TransferState::Data) {
            throw Error(ErrorCode::InvalidArgument, "Upload accepts only data and abort fragments");
        }
        const auto iv_size = next_chunk_ == 0 ? IvSize(room_.cipher) : 0;
        if (next_chunk_ >= total_chunks_ || fragment.ciphertext.empty() ||
            fragment.ciphertext.size() > MAX_FRAGMENT_BYTES || fragment.iv.size() != iv_size) {
            throw Error(ErrorCode::InvalidArgument, "Invalid ciphertext, IV or chunk index");
        }

        published_ = true;
        publisher_->Publish(fragment, room.Other(sender_id_).connection_id);
        ++next_chunk_;
    }

    auto CipherUpload::Finish(
        const ChatRoom &room
    ) -> bool {
        RequireSameConnections(room);
        if (!aborted_ && next_chunk_ != total_chunks_) {
            throw Error(ErrorCode::InvalidArgument, "Cipher transfer ended before all chunks arrived");
        }
        PublishTerminal(aborted_ ? TransferState::Aborted : TransferState::Completed);
        finished_ = true;
        return !aborted_;
    }

    auto CipherUpload::PublishTerminal(
        TransferState state
    ) -> void {
        publisher_->Publish(
            { room_.id, transfer_id_, next_chunk_, total_chunks_, {}, {}, state },
            room_.Other(sender_id_).connection_id
        );
    }

} // namespace krypton::server::services
