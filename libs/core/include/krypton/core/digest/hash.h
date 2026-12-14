#ifndef KRYPTON_CORE_HASH_H
#define KRYPTON_CORE_HASH_H

#include <string>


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

} // namespace krypton::core

#endif //KRYPTON_CORE_HASH_H
