#ifndef KRYPTON_SERVER_CHAT_ENDPOINT_H
#define KRYPTON_SERVER_CHAT_ENDPOINT_H

#include <krypton/services/chat_service.h>

#include <chat.grpc.pb.h>


namespace krypton::server::services {

    class AuthService;

}

namespace krypton::server::rpc {

    // TODO: rename UploadCipherStream & ReceiveCipherStream?
    class ChatEndpoint : public api::v1::ChatService::Service {
    public:
        ChatEndpoint(
            std::shared_ptr<services::ChatService> chats,
            std::shared_ptr<services::AuthService> auth
        );

    public:
        auto CreateChat(
            grpc::ServerContext *,
            const api::v1::CreateChatRequest *,
            api::v1::Chat *
        ) -> grpc::Status override;

        auto DeleteChat(
            grpc::ServerContext *,
            const api::v1::DeleteChatRequest *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto JoinChat(
            grpc::ServerContext *,
            const api::v1::JoinChatRequest *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto LeaveChat(
            grpc::ServerContext *,
            const api::v1::LeaveChatRequest *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto ListChats(
            grpc::ServerContext *,
            const google::protobuf::Empty *,
            api::v1::ListChatsResponse *
        ) -> grpc::Status override;

        auto SendPublicKey(
            grpc::ServerContext *,
            const api::v1::SendPublicKeyRequest *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto UploadCipherStream(
            grpc::ServerContext *,
            grpc::ServerReader<api::v1::CipherFragment> *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto ReceiveCipherStream(
            grpc::ServerContext *,
            const google::protobuf::Empty *,
            grpc::ServerWriter<api::v1::CipherFragment> *
        ) -> grpc::Status override;

    private:
        std::shared_ptr<services::ChatService> chats_;
        std::shared_ptr<services::AuthService> auth_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_CHAT_ENDPOINT_H
