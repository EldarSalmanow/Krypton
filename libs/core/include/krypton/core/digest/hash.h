#ifndef KRYPTON_HASH_H
#define KRYPTON_HASH_H

#include <string>
#include <string_view>


namespace krypton::core {

    class IHasher {
    public:
        virtual ~IHasher() = default;

    public:
        virtual auto Hash(
            const std::string &data
        ) const -> std::string = 0;

        virtual auto Verify(
            const std::string &data,
            const std::string &hash
        ) const -> bool = 0;
    };

    class Argon2Hasher final : public IHasher {
    public:
        auto Hash(
            const std::string &data
        ) const -> std::string override;

        auto Verify(
            const std::string &data,
            const std::string &hash
        ) const -> bool override;
    };

    auto Sha256Hex(std::string_view data) -> std::string;
    auto GenerateToken() -> std::string;

} // namespace krypton::core

#endif //KRYPTON_HASH_H
