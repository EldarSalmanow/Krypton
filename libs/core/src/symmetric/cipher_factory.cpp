#include <krypton/core/symmetric/cipher_factory.h>

#include <krypton/core/symmetric/algorithms/mac_guffin_algorithm.h>
#include <krypton/core/symmetric/algorithms/rc6_algorithm.h>
#include <krypton/core/symmetric/modes/cipher_mode.h>
#include <krypton/core/symmetric/modes/padding_mode.h>

#include <memory>
#include <stdexcept>
#include <utility>


namespace krypton::core {

    namespace {

        auto CreateCipher(
            CipherAlgorithm algorithm
        ) -> std::unique_ptr<ISymmetricBlockCipher> {
            switch (algorithm) {
                case CipherAlgorithm::MacGuffin: {
                    return std::make_unique<MacGuffinAlgorithm>();
                }
                case CipherAlgorithm::RC6: {
                    return std::make_unique<RC6Algorithm>();
                }
            }

            throw std::invalid_argument("Unknown cipher algorithm");
        }

    } // namespace

    auto CipherFactory::Create(
        CipherSettings settings,
        std::span<const std::uint8_t> key,
        const CipherParams &params
    ) -> SymmetricCipherContext {
        auto cipher = CreateCipher(settings.algorithm);

        const auto iv_size = settings.mode == CipherMode::ECB ? 0 : cipher->BlockSize();

        if (params.iv.size() != iv_size) {
            throw std::invalid_argument("Invalid initialization vector size");
        }

        cipher->SetEncryptionKey(key);

        auto mode = CipherModeFactory::Create(settings.mode, params);
        auto padding = PaddingModeFactory::Create(settings.padding);

        return {
            std::move(cipher),
            std::move(mode),
            std::move(padding)
        };
    }

} // namespace krypton::core
