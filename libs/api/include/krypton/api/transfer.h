#ifndef KRYPTON_API_TRANSFER_H
#define KRYPTON_API_TRANSFER_H

#include <chat.pb.h>

#include <functional>
#include <string>
#include <vector>

namespace krypton::api {

    struct CipherPacket {
        std::vector<std::uint8_t> iv;
        std::vector<std::uint8_t> ciphertext;
    };

    [[nodiscard]] auto IsFirstCipherFragment(const v1::CipherFragment &fragment) -> bool;

    // Валидирует порядок, размер чанков и размер IV (используется и сервером, и клиентом)
    class TransferSequence {
    public:
        TransferSequence(const v1::CipherFragment &first, std::size_t expected_iv_size);

        auto Push(const v1::CipherFragment &fragment) -> bool;

        [[nodiscard]] auto Progress() const noexcept -> double;
        [[nodiscard]] auto HasAllChunks() const noexcept -> bool;
        [[nodiscard]] auto State() const noexcept -> v1::TransferState;
        [[nodiscard]] auto MakeTerminal(v1::TransferState state) const -> v1::CipherFragment;

    private:
        [[nodiscard]] auto IsValidNext(const v1::CipherFragment &fragment) const -> bool;

        std::string chat_id_;
        std::string transfer_id_;
        std::size_t iv_size_;
        std::uint64_t total_;
        std::uint64_t next_ = 0;
        v1::TransferState state_ = v1::TRANSFER_DATA;
    };

    // Клиентский сборщик входящего потока фрагментов в целый CipherPacket
    class FragmentAssembler {
    public:
        FragmentAssembler(const v1::CipherFragment &first, std::size_t expected_iv_size);

        auto Push(const v1::CipherFragment &fragment) -> bool;

        [[nodiscard]] auto Progress() const noexcept -> double;
        [[nodiscard]] auto State() const noexcept -> v1::TransferState;
        [[nodiscard]] auto TakePacket() && -> CipherPacket;

    private:
        TransferSequence sequence_;
        CipherPacket packet_;
    };

    // Нарезает CipherPacket на чанки TRANSFER_DATA.
    // Важно: финальный TRANSFER_COMPLETED синтезируется сервером после получения всех чанков.
    auto WriteCipherFragments(
        const std::string &chat_id,
        const std::string &transfer_id,
        const CipherPacket &packet,
        const std::function<bool(const v1::CipherFragment &, double)> &write
    ) -> bool;

} // namespace krypton::api

#endif //KRYPTON_API_TRANSFER_H
