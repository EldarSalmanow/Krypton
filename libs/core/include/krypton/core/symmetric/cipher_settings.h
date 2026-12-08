#ifndef KRYPTON_CIPHER_SETTINGS_H
#define KRYPTON_CIPHER_SETTINGS_H

#include <cstddef>


namespace krypton::core {

    enum class CipherAlgorithm { MacGuffin, RC6 };
    enum class CipherMode { ECB, CBC, PCBC, CFB, OFB, CTR, RandomDelta };
    enum class PaddingMode { ANSI_X923, ISO_10126, PKCS7, Zeros };

    struct CipherSettings {
        CipherAlgorithm algorithm;
        CipherMode mode;
        PaddingMode padding;
    };

    auto CipherIvSize(
        CipherSettings settings
    ) -> std::size_t;

} // namespace krypton::core

#endif //KRYPTON_CIPHER_SETTINGS_H
