#ifndef KRYPTON_CLIENT_RESULT_H
#define KRYPTON_CLIENT_RESULT_H

#include <tl/expected.hpp>

#include <functional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <type_traits>
#include <utility>


namespace krypton::client {

    enum class ErrorCode {
        InvalidArgument, NotFound, AlreadyExists, NotReady,
        Unavailable, Unauthorized, Storage, Cancelled, Internal
    };

    struct Error {
        ErrorCode code;
        std::string message;
    };

    template<typename T = void>
    using Result = tl::expected<T, Error>;

    inline auto Fail(
        ErrorCode code,
        std::string message
    ) -> tl::unexpected<Error> {
        return tl::make_unexpected(Error{code, std::move(message)});
    }

    template<typename Function>
    auto TryInvoke(
        Function operation,
        std::stop_token stop = {}
    ) -> Result<std::invoke_result_t<Function>> {
        try {
            if constexpr (std::is_void_v<std::invoke_result_t<Function>>) {
                operation();

                return {};
            } else {
                return operation();
            }
        } catch (const std::invalid_argument &error) {
            return Fail(ErrorCode::InvalidArgument, error.what());
        } catch (const std::exception &error) {
            if (stop.stop_requested()) {
                return Fail(ErrorCode::Cancelled, "Операция отменена");
            }

            return Fail(ErrorCode::Internal, error.what());
        }
    }

} // namespace krypton::client

#endif //KRYPTON_CLIENT_RESULT_H
