#include <krypton/rpc/notification_endpoint.h>

#include <krypton/api/protocol.h>

#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    namespace {

        using namespace std::chrono_literals;

    } // namespace

    NotificationEndpoint::NotificationEndpoint(
        std::shared_ptr<services::NotificationService> notifications,
        std::shared_ptr<services::AuthService> auth
    ) : notifications_(std::move(notifications)),
        auth_(std::move(auth)) {}

    auto NotificationEndpoint::Subscribe(
        grpc::ServerContext *context,
        const google::protobuf::Empty *,
        grpc::ServerWriter<api::v1::Notification> *writer
    ) -> grpc::Status {
        return RunAuthorized("Subscribe", *context, *auth_, [&] (AuthContext &auth_context) {
            notifications_->Stream(
                auth_context.session.user,
                [&] {
                    context->AddInitialMetadata(api::STREAM_READY_METADATA_KEY, "1");

                    writer->SendInitialMetadata();
                },
                [&] (const bool has_event) {
                    auth_context.RefreshIf(has_event, 2s);
                },
                [writer] (const api::v1::Notification &notification) {
                    return writer->Write(notification);
                }
            );
        });
    }

} // namespace krypton::server::rpc
