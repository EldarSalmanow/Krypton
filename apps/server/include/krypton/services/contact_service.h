#ifndef KRYPTON_SERVER_CONTACT_SERVICE_H
#define KRYPTON_SERVER_CONTACT_SERVICE_H

#include <krypton/repositories/models.h>
#include <krypton/services/notification_service.h>


namespace krypton::server::repositories {

    class ContactRepository;

}

namespace krypton::server::services {

    class ContactService {
    public:
        ContactService(
            std::shared_ptr<repositories::ContactRepository> contacts,
            std::shared_ptr<NotificationService> notifications
        );

    public:
        auto CreateInvite(
            const User &user,
            const std::string &login
        ) -> void;

        auto RespondToInvite(
            const User &user,
            const std::string &invite_id,
            bool accept
        ) -> void;

        auto Delete(
            const User &user,
            const std::string &peer_id
        ) -> void;

        auto List(
            const User &user
        ) -> std::vector<ContactRelation>;

    private:
        std::shared_ptr<repositories::ContactRepository> contacts_;
        std::shared_ptr<NotificationService> notifications_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_SERVER_CONTACT_SERVICE_H
