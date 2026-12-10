#include <krypton/repositories/repository.h>


namespace krypton::server::repositories {

    IRepository::IRepository(
        std::shared_ptr<storage::IPostgresStorage> storage
    ) : storage_(std::move(storage)) {}

    IRepository::~IRepository() = default;

} // namespace krypton::server::repositories
