#ifndef KRYPTON_SERVER_ERROR_H
#define KRYPTON_SERVER_ERROR_H

#include <stdexcept>


namespace krypton::server {

    enum class ErrorCode {
        InvalidArgument, Unauthenticated, NotFound, AlreadyExists,
        FailedPrecondition, ResourceExhausted, Unavailable, Cancelled
    };

    class Error final : public std::runtime_error {
    public:
        Error(
            ErrorCode code,
            const char *message
        ) : std::runtime_error(message), code_(code) {}

        auto Code() const -> ErrorCode {
            return code_;
        }

    private:
        ErrorCode code_;
    };

} // namespace krypton::server

#endif //KRYPTON_SERVER_ERROR_H
