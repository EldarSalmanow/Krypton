#ifndef KRYPTON_SERVER_REPOSITORY_H
#define KRYPTON_SERVER_REPOSITORY_H

#include <krypton/storage/postgres_storage.h>


namespace krypton::server::repositories {

    class IRepository {
    protected:
        explicit IRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        );

    public:
        virtual ~IRepository();

    protected:
        std::shared_ptr<storage::IPostgresStorage> storage_;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_SERVER_REPOSITORY_H
