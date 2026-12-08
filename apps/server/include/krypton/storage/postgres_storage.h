#ifndef KRYPTON_SERVER_POSTGRES_STORAGE_H
#define KRYPTON_SERVER_POSTGRES_STORAGE_H

#include <krypton/storage/storage.h>

#include <pqxx/pqxx>

#include <string>


namespace krypton::server::storage {

    using IPostgresStorage = IStorage<pqxx::connection, pqxx::nontransaction, pqxx::work>;

    class PostgresStorage final : public IPostgresStorage {
    public:
        PostgresStorage(
            std::string connection_string,
            std::size_t pool_size
        );

    public:
        auto Acquire() -> std::shared_ptr<pqxx::connection> override;

    private:
        struct Pool;
        std::shared_ptr<Pool> pool_;
    };

} // namespace krypton::server::storage

#endif //KRYPTON_SERVER_POSTGRES_STORAGE_H
