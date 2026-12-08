#ifndef KRYPTON_SERVER_CHAT_ENDPOINT_H
#define KRYPTON_SERVER_CHAT_ENDPOINT_H

#include <krypton/services/chat_service.h>

#include "chat.grpc.pb.h"


namespace krypton::server::services {

    class AuthService;

}

namespace krypton::server::rpc {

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
            api::v1::ChatSessionInfo *
        ) -> grpc::Status override;

        auto CloseChat(
            grpc::ServerContext *,
            const api::v1::ChatIdRequest *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto JoinChat(
            grpc::ServerContext *,
            const api::v1::ChatIdRequest *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto LeaveChat(
            grpc::ServerContext *,
            const api::v1::LeaveChatRequest *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto GetActiveChats(
            grpc::ServerContext *,
            const api::v1::Empty *,
            api::v1::ActiveChatsResponse *
        ) -> grpc::Status override;

        auto SendPublicKey(
            grpc::ServerContext *,
            const api::v1::DhPublicKey *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto UploadCipherStream(
            grpc::ServerContext *,
            grpc::ServerReader<api::v1::CipherFragment> *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto SubscribeEvents(
            grpc::ServerContext *,
            const api::v1::Empty *,
            grpc::ServerWriter<api::v1::ServerEvent> *
        ) -> grpc::Status override;

    private:
        std::shared_ptr<services::ChatService> chats_;
        std::shared_ptr<services::AuthService> auth_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_CHAT_ENDPOINT_H
