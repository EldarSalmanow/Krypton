#ifndef KRYPTON_CORE_CIPHER_SETTINGS_H
#define KRYPTON_CORE_CIPHER_SETTINGS_H


namespace krypton::core {

    enum class CipherAlgorithm {
        MacGuffin,
        RC6
    };

    enum class CipherMode {
        ECB,
        CBC,
        PCBC,
        CFB,
        OFB,
        CTR,
        RandomDelta
    };

    enum class PaddingMode {
        ANSI_X923,
        ISO_10126,
        PKCS7,
        Zeros
    };

    struct CipherSettings {
        CipherAlgorithm algorithm;
        CipherMode mode;
        PaddingMode padding;
    };

} // namespace krypton::core

#endif //KRYPTON_CORE_CIPHER_SETTINGS_H
