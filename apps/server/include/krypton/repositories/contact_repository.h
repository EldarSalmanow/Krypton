#ifndef KRYPTON_SERVER_CONTACT_REPOSITORY_H
#define KRYPTON_SERVER_CONTACT_REPOSITORY_H

#include <krypton/repositories/models.h>
#include <krypton/repositories/repository.h>

#include <vector>


namespace krypton::server::repositories {

    class ContactRepository : public IRepository {
    public:
        explicit ContactRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        );

    public:
        auto Request(
            const User &user,
            const std::string &login
        ) -> std::string;

        auto Respond(
            const User &user,
            const std::string &request_id,
            bool accept
        ) -> std::string;

        auto Remove(
            const User &user,
            const std::string &peer_id
        ) -> std::vector<std::string>;

        auto List(
            const User &user
        ) -> std::vector<ContactRelation>;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_SERVER_CONTACT_REPOSITORY_H
