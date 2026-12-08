#include <krypton/api/chat.h>

#include <algorithm>
#include <stdexcept>
#include <utility>


namespace krypton::api {

    static_assert(int(core::CipherAlgorithm::MacGuffin) == v1::CIPHER_MACGUFFIN);
    static_assert(int(core::CipherAlgorithm::RC6) == v1::CIPHER_RC6);
    static_assert(int(core::CipherMode::ECB) == v1::MODE_ECB);
    static_assert(int(core::CipherMode::CBC) == v1::MODE_CBC);
    static_assert(int(core::CipherMode::PCBC) == v1::MODE_PCBC);
    static_assert(int(core::CipherMode::CFB) == v1::MODE_CFB);
    static_assert(int(core::CipherMode::OFB) == v1::MODE_OFB);
    static_assert(int(core::CipherMode::CTR) == v1::MODE_CTR);
    static_assert(int(core::CipherMode::RandomDelta) == v1::MODE_RANDOM_DELTA);
    static_assert(int(core::PaddingMode::ANSI_X923) == v1::PADDING_ANSI_X923);
    static_assert(int(core::PaddingMode::ISO_10126) == v1::PADDING_ISO_10126);
    static_assert(int(core::PaddingMode::PKCS7) == v1::PADDING_PKCS7);
    static_assert(int(core::PaddingMode::Zeros) == v1::PADDING_ZEROS);

    auto ReadCipherSettings(
        const v1::CipherSettings &cipher
    ) -> core::CipherSettings {
        if (!v1::CipherAlgorithm_IsValid(cipher.algorithm()) || !v1::CipherMode_IsValid(cipher.mode()) ||
            !v1::PaddingMode_IsValid(cipher.padding())) {
            throw std::invalid_argument("Unsupported cipher settings");
        }
        return {
            static_cast<core::CipherAlgorithm>(cipher.algorithm()),
            static_cast<core::CipherMode>(cipher.mode()),
            static_cast<core::PaddingMode>(cipher.padding())
        };
    }

    auto WriteCipherSettings(
        core::CipherSettings cipher,
        v1::CipherSettings &output
    ) -> void {
        output.set_algorithm(static_cast<v1::CipherAlgorithm>(cipher.algorithm));
        output.set_mode(static_cast<v1::CipherMode>(cipher.mode));
        output.set_padding(static_cast<v1::PaddingMode>(cipher.padding));
    }

    auto IsFirstCipherFragment(
        const v1::CipherFragment &fragment
    ) -> bool {
        return fragment.state() == v1::TRANSFER_DATA && fragment.chunk_index() == 0;
    }

    TransferSequence::TransferSequence(
        const v1::CipherFragment &first,
        std::size_t iv_size
    ) : chat_id_(first.chat_id()), transfer_id_(first.transfer_id()), iv_size_(iv_size), total_(first.total_chunks()) {
        constexpr auto MAX_CHUNKS = MAX_CIPHER_PACKET_BYTES / CIPHER_CHUNK_BYTES;
        if (total_ == 0 || total_ > MAX_CHUNKS) {
            throw std::invalid_argument("Invalid cipher transfer size");
        }
        if (!IsFirstCipherFragment(first) || !IsValidNext(first)) {
            throw std::invalid_argument("Invalid first cipher fragment");
        }
    }

    auto TransferSequence::IsValidNext(
        const v1::CipherFragment &fragment
    ) const -> bool {
        if (state_ != v1::TRANSFER_DATA || fragment.chat_id() != chat_id_ || fragment.transfer_id() != transfer_id_ ||
            fragment.total_chunks() != total_ || fragment.chunk_index() != next_) {
            return false;
        }
        if (fragment.state() == v1::TRANSFER_DATA) {
            return !HasAllChunks() && !fragment.ciphertext().empty() &&
                   fragment.ciphertext().size() <= CIPHER_CHUNK_BYTES &&
                   fragment.iv().size() == (next_ == 0 ? iv_size_ : 0);
        }
        return fragment.iv().empty() && fragment.ciphertext().empty() &&
               (fragment.state() == v1::TRANSFER_ABORTED ||
                (fragment.state() == v1::TRANSFER_COMPLETED && HasAllChunks()));
    }

    auto TransferSequence::Push(
        const v1::CipherFragment &fragment
    ) -> bool {
        if (!IsValidNext(fragment)) {
            return false;
        }
        state_ = fragment.state();
        if (state_ == v1::TRANSFER_DATA) {
            ++next_;
        }
        return true;
    }

    auto TransferSequence::Progress() const -> double {
        return static_cast<double>(next_) / total_;
    }

    auto TransferSequence::HasAllChunks() const -> bool {
        return next_ == total_;
    }

    auto TransferSequence::State() const -> v1::TransferState {
        return state_;
    }

    auto TransferSequence::Terminal(
        v1::TransferState state
    ) const -> v1::CipherFragment {
        v1::CipherFragment fragment;
        fragment.set_chat_id(chat_id_);
        fragment.set_transfer_id(transfer_id_);
        fragment.set_chunk_index(next_);
        fragment.set_total_chunks(total_);
        fragment.set_state(state);
        return fragment;
    }

    CipherDownload::CipherDownload(
        const v1::CipherFragment &first
    ) : sequence_(first, first.iv().size()) {}

    auto CipherDownload::Push(
        const v1::CipherFragment &fragment
    ) -> bool {
        if (!sequence_.Push(fragment)) {
            return false;
        }
        if (fragment.state() == v1::TRANSFER_DATA) {
            if (fragment.chunk_index() == 0) {
                packet_.iv.assign(fragment.iv().begin(), fragment.iv().end());
            }
            const auto &bytes = fragment.ciphertext();
            packet_.ciphertext.insert(packet_.ciphertext.end(), bytes.begin(), bytes.end());
        }
        return true;
    }

    auto CipherDownload::Sequence() const -> const TransferSequence & {
        return sequence_;
    }

    auto CipherDownload::Packet() && -> CipherPacket {
        return std::move(packet_);
    }

    auto WriteCipherFragments(
        const std::string &chat_id,
        const std::string &transfer_id,
        const CipherPacket &packet,
        const std::function<bool(const v1::CipherFragment &, double)> &write
    ) -> bool {
        const auto size = packet.ciphertext.size();
        if (size == 0 || size > MAX_CIPHER_PACKET_BYTES) {
            throw std::invalid_argument("Invalid cipher packet size");
        }

        v1::CipherFragment fragment;
        fragment.set_chat_id(chat_id);
        fragment.set_transfer_id(transfer_id);
        fragment.set_total_chunks((size + CIPHER_CHUNK_BYTES - 1) / CIPHER_CHUNK_BYTES);
        if (!packet.iv.empty()) {
            fragment.set_iv(packet.iv.data(), packet.iv.size());
        }
        for (std::size_t offset = 0; offset < size; offset += CIPHER_CHUNK_BYTES) {
            fragment.set_chunk_index(offset / CIPHER_CHUNK_BYTES);
            fragment.set_ciphertext(packet.ciphertext.data() + offset, std::min(CIPHER_CHUNK_BYTES, size - offset));
            const auto progress = static_cast<double>(fragment.chunk_index() + 1) / fragment.total_chunks();
            if (!write(fragment, progress)) {
                return false;
            }
            fragment.clear_iv();
        }
        return true;
    }

} // namespace krypton::api
