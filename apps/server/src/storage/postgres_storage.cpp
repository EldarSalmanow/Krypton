#include <krypton/storage/postgres_storage.h>

#include <mutex>


namespace krypton::server::storage {

    class PostgresStorage::Pool {
    public:
        Pool(
            std::string connection_string,
            const std::size_t size
        ) : connection_string_(std::move(connection_string)),
            connections_(size) {}

    public:
        auto Take() -> std::unique_ptr<pqxx::connection> {
            std::unique_lock lock(connections_mutex_);

            connections_available_.wait(lock, [this] {
                return !connections_.empty();
            });

            auto connection = std::move(connections_.back());

            connections_.pop_back();

            return connection;
        }

        auto Return(
            pqxx::connection *connection
        ) -> void {
            const std::lock_guard lock(connections_mutex_);

            connections_.emplace_back(connection);

            connections_available_.notify_one();
        }

        auto ConnectionString() const -> const std::string & {
            return connection_string_;
        }

    private:
        std::string connection_string_;
        std::vector<std::unique_ptr<pqxx::connection>> connections_;
        std::mutex connections_mutex_;
        std::condition_variable connections_available_;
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
                connection = std::make_unique<pqxx::connection>(pool_->ConnectionString());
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
