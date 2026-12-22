#include <krypton/client/services/contact_service.h>

#include <krypton/api/validation.h>


namespace krypton::client::services {

    ContactService::ContactService(
        network::GrpcClient &grpc
    ) : grpc_(grpc) {}

    auto ContactService::ListContacts() -> void {
        const auto list_result = grpc_.ListContacts();

        if (!list_result) {
            Q_EMIT ErrorOccurred(list_result.error());

            return;
        }

        Q_EMIT ContactsChanged(std::move(*list_result));
    }

    auto ContactService::DeleteContact(
        const std::string &user_id
    ) -> void {
        const auto delete_result = grpc_.DeleteContact(user_id);

        if (!delete_result) {
            Q_EMIT ErrorOccurred(delete_result.error());

            return;
        }

        ListContacts();

        Q_EMIT ContactDeleted();
    }

    auto ContactService::CreateInvite(
        const std::string &login
    ) -> void {
        if (!api::IsValidLogin(login)) {
            Q_EMIT ErrorOccurred(Error{
                .code = ErrorCode::InvalidArgument,
                .message = "Некорректный логин"
            });

            return;
        }

        const auto create_result = grpc_.CreateInvite(login);

        if (!create_result) {
            Q_EMIT ErrorOccurred(create_result.error());

            return;
        }

        Q_EMIT InviteSent(login);

        ListContacts();
    }

    auto ContactService::RespondToInvite(
        const std::string &invite_id,
        bool accept
    ) -> void {
        const auto respond_result = grpc_.RespondToInvite(invite_id, accept);

        if (!respond_result) {
            Q_EMIT ErrorOccurred(respond_result.error());

            return;
        }

        ListContacts();
    }

} // namespace krypton::client::services
