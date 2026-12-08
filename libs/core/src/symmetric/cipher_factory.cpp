#include <krypton/core/symmetric/cipher_factory.h>

#include <krypton/core/base/random.h>
#include <krypton/core/symmetric/algorithms/mac_guffin_algorithm.h>
#include <krypton/core/symmetric/algorithms/rc6_algorithm.h>
#include <krypton/core/symmetric/modes/cipher_mode.h>
#include <krypton/core/symmetric/modes/padding_mode.h>

#include <stdexcept>
#include <utility>


namespace krypton::core {
    namespace {
        constexpr std::size_t KEY_BYTES = 16;

        auto SessionCipherKey(
            std::span<const std::uint8_t> key
        ) -> std::span<const std::uint8_t> {
            if (key.size() < KEY_BYTES) {
                throw std::invalid_argument("Invalid session key");
            }
            return key.first(KEY_BYTES);
        }

        auto CreateCipher(
            CipherAlgorithm algorithm
        ) -> std::unique_ptr<ISymmetricBlockCipher> {
            switch (algorithm) {
                case CipherAlgorithm::MacGuffin: return std::make_unique<MacGuffinAlgorithm>();
                case CipherAlgorithm::RC6: return std::make_unique<RC6Algorithm>();
            }
            throw std::invalid_argument("Unknown cipher algorithm");
        }

        auto SessionParams(
            CipherMode mode,
            std::span<const std::uint8_t> key,
            std::span<const std::uint8_t> iv
        ) -> CipherParams {
            CipherParams params{{iv.begin(), iv.end()}, {}};
            if (mode == CipherMode::RandomDelta) {
                if (key.size() < KEY_BYTES + sizeof(std::uint64_t)) {
                    throw std::invalid_argument("Invalid session key");
                }
                std::uint64_t delta = 0;
                for (const auto byte : key.subspan(KEY_BYTES, sizeof(delta))) {
                    delta = (delta << 8) | byte;
                }
                params.additional_args.emplace_back(delta | std::uint64_t{1});
            }
            return params;
        }
    } // namespace

    auto CipherIvSize(
        CipherSettings settings
    ) -> std::size_t {
        return settings.mode == CipherMode::ECB ? 0 : CreateCipher(settings.algorithm)->BlockSize();
    }

    auto CipherFactory::RandomIv(CipherSettings settings) -> std::vector<std::uint8_t> {
        std::vector<std::uint8_t> iv(CipherIvSize(settings));
        FillRandomBytes(iv);
        return iv;
    }

    auto CipherFactory::Create(
        CipherSettings settings,
        std::span<const std::uint8_t> session_key,
        std::span<const std::uint8_t> iv
    ) -> SymmetricCipherContext {
        auto cipher = CreateCipher(settings.algorithm);
        const auto key = SessionCipherKey(session_key);
        const auto params = SessionParams(settings.mode, session_key, iv);
        if (iv.size() != (settings.mode == CipherMode::ECB ? 0 : cipher->BlockSize())) {
            throw std::invalid_argument("Invalid cipher or initialization vector");
        }

        auto mode = CipherModeFactory::Create(settings.mode, params);
        auto padding = PaddingModeFactory::Create(settings.padding);
        cipher->SetEncryptionKey(key);
        cipher->SetDecryptionKey(key);
        return SymmetricCipherContext(std::move(cipher), std::move(mode), std::move(padding));
    }

} // namespace krypton::core
