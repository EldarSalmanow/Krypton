#include <krypton/rpc/transfer_endpoint.h>

#include <krypton/api/protocol.h>
#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    namespace {

        using namespace std::chrono_literals;

    } // namespace

    TransferEndpoint::TransferEndpoint(
        std::shared_ptr<services::TransferService> transfers,
        std::shared_ptr<services::AuthService> auth
    ) : transfers_(std::move(transfers)),
        auth_(std::move(auth)) {}

    auto TransferEndpoint::Upload(
        grpc::ServerContext *context,
        grpc::ServerReader<api::v1::Fragment> *reader,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("Upload", *context, *auth_, [&] (AuthContext &auth_context) {
            transfers_->Upload(auth_context.session, [&] (api::v1::Fragment &fragment) {
                const auto received = reader->Read(&fragment);

                auth_context.RefreshIfDue(2s);

                return received;
            });
        });
    }

    auto TransferEndpoint::Receive(
        grpc::ServerContext *context,
        const google::protobuf::Empty *,
        grpc::ServerWriter<api::v1::Fragment> *writer
    ) -> grpc::Status {
        return RunAuthorized("Receive", *context, *auth_, [&] (AuthContext &auth_context) {
            transfers_->Receive(
                auth_context.session,
                [&] {
                    context->AddInitialMetadata(api::STREAM_READY_METADATA_KEY, "1");

                    writer->SendInitialMetadata();
                },
                [&] (bool has_data) {
                    auth_context.RefreshIf(has_data, 2s);
                },
                [writer] (const api::v1::Fragment &fragment) {
                    return writer->Write(fragment);
                }
            );
        });
    }

} // namespace krypton::server::rpc
