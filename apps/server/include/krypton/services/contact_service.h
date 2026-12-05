#ifndef KRYPTON_CONTACT_SERVICE_H
#define KRYPTON_CONTACT_SERVICE_H

#include <krypton/events/event_subscriptions.h>

#include <vector>


namespace krypton::server::repositories {
    class ContactRepository;
}


namespace krypton::server::services {

    class ContactService {
    public:
        ContactService(
            std::shared_ptr<repositories::ContactRepository> contacts,
            std::shared_ptr<events::EventSubscriptions> events
        );

        auto Request(
            const User &user,
            const std::string &target
        ) -> void;
        auto Respond(
            const User &user,
            const std::string &request_id,
            bool accept
        ) -> void;
        auto Remove(
            const User &user,
            const std::string &target
        ) -> void;
        auto List(
            const User &user
        ) -> std::vector<ContactRelation>;

    private:
        std::shared_ptr<repositories::ContactRepository> contacts_;
        std::shared_ptr<events::EventSubscriptions> events_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_CONTACT_SERVICE_H
