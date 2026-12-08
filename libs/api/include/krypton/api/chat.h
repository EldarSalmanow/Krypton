#ifndef KRYPTON_API_CHAT_H
#define KRYPTON_API_CHAT_H

#include <chat.pb.h>
#include <krypton/core/symmetric/cipher_settings.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>


namespace krypton::api {

    auto ReadCipherSettings(
        const v1::CipherSettings &cipher
    ) -> core::CipherSettings;

    auto WriteCipherSettings(
        core::CipherSettings cipher,
        v1::CipherSettings &output
    ) -> void;

    inline constexpr std::size_t MAX_ATTACHMENT_BYTES = 64 * 1024 * 1024;
    inline constexpr std::size_t CIPHER_CHUNK_BYTES = 512 * 1024;
    inline constexpr std::size_t MAX_CIPHER_PACKET_BYTES = MAX_ATTACHMENT_BYTES + CIPHER_CHUNK_BYTES;

    struct CipherPacket {
        std::vector<std::uint8_t> iv;
        std::vector<std::uint8_t> ciphertext;
    };

    auto IsFirstCipherFragment(
        const v1::CipherFragment &fragment
    ) -> bool;

    class TransferSequence {
    public:
        TransferSequence(
            const v1::CipherFragment &first,
            std::size_t iv_size
        );

        auto Push(const v1::CipherFragment &fragment) -> bool;
        auto Progress() const -> double;
        auto HasAllChunks() const -> bool;
        auto State() const -> v1::TransferState;
        auto Terminal(v1::TransferState state) const -> v1::CipherFragment;

    private:
        auto IsValidNext(const v1::CipherFragment &fragment) const -> bool;

        std::string chat_id_;
        std::string transfer_id_;
        std::size_t iv_size_;
        std::uint64_t total_;
        std::uint64_t next_ = 0;
        v1::TransferState state_ = v1::TRANSFER_DATA;
    };

    class CipherDownload {
    public:
        explicit CipherDownload(const v1::CipherFragment &first);

        auto Push(const v1::CipherFragment &fragment) -> bool;
        auto Sequence() const -> const TransferSequence &;
        auto Packet() && -> CipherPacket;

    private:
        TransferSequence sequence_;
        CipherPacket packet_;
    };

    auto WriteCipherFragments(
        const std::string &chat_id,
        const std::string &transfer_id,
        const CipherPacket &packet,
        const std::function<bool(const v1::CipherFragment &, double)> &write
    ) -> bool;

} // namespace krypton::api

#endif //KRYPTON_API_CHAT_H
