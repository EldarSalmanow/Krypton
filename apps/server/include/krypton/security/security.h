#ifndef KRYPTON_SECURITY_H
#define KRYPTON_SECURITY_H

#include <string>
#include <string_view>


namespace krypton::server::security {

    // TODO: remove hasher
    class IPasswordHasher {
    public:
        virtual ~IPasswordHasher() = default;

        virtual auto Hash(std::string_view password) const -> std::string = 0;
        virtual auto Verify(std::string_view password, std::string_view hash) const -> bool = 0;
    };

    class Argon2PasswordHasher final : public IPasswordHasher {
    public:
        auto Hash(std::string_view password) const -> std::string override;
        auto Verify(std::string_view password, std::string_view hash) const -> bool override;
    };

    class ISessionTokens {
    public:
        virtual ~ISessionTokens() = default;

        virtual auto Generate() const -> std::string = 0;
        virtual auto Digest(std::string_view token) const -> std::string = 0;
    };

    class SessionTokens final : public ISessionTokens {
    public:
        auto Generate() const -> std::string override;
        auto Digest(std::string_view token) const -> std::string override;
    };

} // namespace krypton::server::security

#endif //KRYPTON_SECURITY_H
