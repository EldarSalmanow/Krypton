#include <krypton/storage/postgres_storage.h>

#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <vector>


namespace krypton::server::storage {

    struct PostgresStorage::Pool {
        Pool(
            std::string connection_string,
            std::size_t size
        ) : connection_string(std::move(connection_string)),
            connections(size) {}

        auto Take() -> std::unique_ptr<pqxx::connection> {
            std::unique_lock lock(mutex);

            available.wait(lock, [this] {
                return !connections.empty();
            });

            auto connection = std::move(connections.back());

            connections.pop_back();

            return connection;
        }

        auto Return(
            pqxx::connection *connection
        ) -> void {
            const std::lock_guard lock(mutex);

            connections.emplace_back(connection);

            available.notify_one();
        }

        std::string connection_string;
        std::vector<std::unique_ptr<pqxx::connection>> connections;
        std::mutex mutex;
        std::condition_variable available;
    };

    PostgresStorage::PostgresStorage(
        std::string connection_string,
        std::size_t pool_size
    ) : pool_(std::make_shared<Pool>(std::move(connection_string), pool_size)) {
        if (pool_size == 0) {
            throw std::invalid_argument("PostgreSQL connection pool must have at least one slot!");
        }
    }

    auto PostgresStorage::Acquire() -> std::shared_ptr<pqxx::connection> {
        auto connection = pool_->Take();

        try {
            if (!connection || !connection->is_open()) {
                connection = std::make_unique<pqxx::connection>(pool_->connection_string);
            }
        } catch (...) {
            pool_->Return(nullptr);

            throw;
        }

        return {
            connection.release(),
            [pool = pool_] (pqxx::connection *pg_connection) {
                pool->Return(pg_connection);
            }
        };
    }

} // namespace krypton::server::storage
