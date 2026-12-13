#ifndef KRYPTON_SERVER_NOTIFICATION_ENDPOINT_H
#define KRYPTON_SERVER_NOTIFICATION_ENDPOINT_H

#include <krypton/services/notification_service.h>

#include <notification.grpc.pb.h>


namespace krypton::server::services {

    class AuthService;

}

namespace krypton::server::rpc {

    class NotificationEndpoint : public api::v1::NotificationService::Service {
    public:
        NotificationEndpoint(
            std::shared_ptr<services::NotificationService> notifications,
            std::shared_ptr<services::AuthService> auth
        );

    public:
        auto Subscribe(
            grpc::ServerContext *,
            const google::protobuf::Empty *,
            grpc::ServerWriter<api::v1::Notification> *
        ) -> grpc::Status override;

    private:
        std::shared_ptr<services::NotificationService> notifications_;
        std::shared_ptr<services::AuthService> auth_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_NOTIFICATION_ENDPOINT_H
