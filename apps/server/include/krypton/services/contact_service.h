#ifndef KRYPTON_CONTACT_SERVICE_H
#define KRYPTON_CONTACT_SERVICE_H

#include <krypton/domain/repositories.h>
#include <krypton/services/event_hub.h>


namespace krypton::server::services {

    class ContactService {
    public:
        ContactService(std::shared_ptr<domain::IContactRepository> contacts, std::shared_ptr<EventHub> events);

        auto Request(const domain::User &user, const std::string &target) -> void;
        auto Respond(const domain::User &user, const std::string &request_id, bool accept) -> void;
        auto Remove(const domain::User &user, const std::string &target) -> void;
        auto List(const domain::User &user) -> std::vector<domain::ContactRelation>;

    private:
        std::shared_ptr<domain::IContactRepository> contacts_;
        std::shared_ptr<EventHub> events_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_CONTACT_SERVICE_H
