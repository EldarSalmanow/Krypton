#ifndef KRYPTON_REPOSITORY_H
#define KRYPTON_REPOSITORY_H

#include <krypton/storage/postgres_storage.h>


namespace krypton::server::repositories {

    class IRepository {
    public:
        virtual ~IRepository() = default;

    protected:
        explicit IRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        ) : storage_(std::move(storage)) {}

    protected:
        std::shared_ptr<storage::IPostgresStorage> storage_;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_REPOSITORY_H
