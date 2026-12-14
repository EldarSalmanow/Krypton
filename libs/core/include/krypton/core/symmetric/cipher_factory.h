#ifndef KRYPTON_CIPHER_FACTORY_H
#define KRYPTON_CIPHER_FACTORY_H

#include <krypton/core/symmetric/cipher_context.h>
#include <krypton/core/symmetric/cipher_settings.h>

#include <cstdint>
#include <span>


namespace krypton::core {

    class CipherFactory {
    public:
        static auto Create(
            CipherSettings settings,
            std::span<const std::uint8_t> key,
            const CipherParams &params = {}
        ) -> SymmetricCipherContext;
    };

} // namespace krypton::core

#endif //KRYPTON_CIPHER_FACTORY_H
