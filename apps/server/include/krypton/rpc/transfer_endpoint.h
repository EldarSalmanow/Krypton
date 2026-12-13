#ifndef KRYPTON_SERVER_TRANSFER_ENDPOINT_H
#define KRYPTON_SERVER_TRANSFER_ENDPOINT_H

#include <krypton/services/transfer_service.h>

#include <transfer.grpc.pb.h>


namespace krypton::server::services {

    class AuthService;

}

namespace krypton::server::rpc {

    class TransferEndpoint : public api::v1::TransferService::Service {
    public:
        TransferEndpoint(
            std::shared_ptr<services::TransferService> transfers,
            std::shared_ptr<services::AuthService> auth
        );

    public:
        auto Upload(
            grpc::ServerContext *,
            grpc::ServerReader<api::v1::Fragment> *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto Receive(
            grpc::ServerContext *,
            const google::protobuf::Empty *,
            grpc::ServerWriter<api::v1::Fragment> *
        ) -> grpc::Status override;

    private:
        std::shared_ptr<services::TransferService> transfers_;
        std::shared_ptr<services::AuthService> auth_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_TRANSFER_ENDPOINT_H
