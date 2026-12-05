#ifndef KRYPTON_CONTACT_REPOSITORY_H
#define KRYPTON_CONTACT_REPOSITORY_H

#include <krypton/repositories/repository.h>
#include <krypton/server/models.h>

#include <vector>


namespace krypton::server::repositories {

    class ContactRepository final : public IRepository {
    public:
        explicit ContactRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        );

        auto Request(
            const User &user,
            const std::string &target
        ) -> ContactRelation;
        auto Respond(
            const User &user,
            const std::string &request_id,
            bool accept
        ) -> ContactRelation;
        auto Remove(
            const User &user,
            const std::string &target
        ) -> std::pair<ContactRelation, std::vector<ChatRoom>>;
        auto List(
            const User &user
        ) -> std::vector<ContactRelation>;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_CONTACT_REPOSITORY_H
