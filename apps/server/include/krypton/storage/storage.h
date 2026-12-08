#ifndef KRYPTON_SERVER_STORAGE_H
#define KRYPTON_SERVER_STORAGE_H

#include <memory>
#include <string_view>
#include <type_traits>
#include <utility>


namespace krypton::server::storage {

    template<typename Connection,
             typename QueryContext,
             typename TransactionContext>
    class IStorage {
    public:
        virtual ~IStorage() = default;

    public:
        template<typename... Args>
        auto Execute(
            std::string_view sql,
            Args &&...args
        ) {
            const auto connection = Acquire();

            QueryContext query(*connection);

            return query.exec(sql, std::forward<Args>(args)...);
        }

        template<typename Operation>
        auto Transaction(
            Operation operation
        ) {
            const auto connection = Acquire();

            TransactionContext transaction(*connection);
            if constexpr (std::is_void_v<std::invoke_result_t<Operation &, TransactionContext &>>) {
                operation(transaction);

                transaction.commit();
            } else {
                auto result = operation(transaction);

                transaction.commit();

                return result;
            }
        }

    public:
        virtual auto Acquire() -> std::shared_ptr<Connection> = 0;
    };

} // namespace krypton::server::storage

#endif //KRYPTON_SERVER_STORAGE_H
