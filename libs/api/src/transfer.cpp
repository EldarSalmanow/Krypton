#include <krypton/api/transfer.h>
#include <krypton/api/protocol.h>

#include <algorithm>
#include <stdexcept>
#include <utility>


namespace krypton::api {

    auto IsFirstCipherFragment(const v1::CipherFragment &fragment) -> bool {
        return fragment.state() == v1::TRANSFER_DATA && fragment.chunk_index() == 0;
    }

    TransferSequence::TransferSequence(
        const v1::CipherFragment &first,
        std::size_t expected_iv_size
    ) : chat_id_(first.chat_id()),
        transfer_id_(first.transfer_id()),
        iv_size_(expected_iv_size),
        total_(first.total_chunks()) {
        if (total_ == 0 || total_ > MAX_CIPHER_CHUNKS) {
            throw std::invalid_argument("Invalid cipher transfer size");
        }
        if (!IsFirstCipherFragment(first) || !IsValidNext(first)) {
            throw std::invalid_argument("Invalid first cipher fragment");
        }
    }

    auto TransferSequence::IsValidNext(const v1::CipherFragment &fragment) const -> bool {
        if (state_ != v1::TRANSFER_DATA ||
            fragment.chat_id() != chat_id_ ||
            fragment.transfer_id() != transfer_id_ ||
            fragment.total_chunks() != total_ ||
            fragment.chunk_index() != next_) {
            return false;
        }

        if (fragment.state() == v1::TRANSFER_DATA) {
            return !HasAllChunks() &&
                   !fragment.ciphertext().empty() &&
                   fragment.ciphertext().size() <= CIPHER_CHUNK_BYTES &&
                   fragment.iv().size() == (next_ == 0 ? iv_size_ : 0);
        }

        return fragment.iv().empty() &&
               fragment.ciphertext().empty() &&
               (fragment.state() == v1::TRANSFER_ABORTED ||
                (fragment.state() == v1::TRANSFER_COMPLETED && HasAllChunks()));
    }

    auto TransferSequence::Push(const v1::CipherFragment &fragment) -> bool {
        if (!IsValidNext(fragment)) {
            return false;
        }
        state_ = fragment.state();
        if (state_ == v1::TRANSFER_DATA) {
            ++next_;
        }
        return true;
    }

    auto TransferSequence::Progress() const noexcept -> double {
        return static_cast<double>(next_) / static_cast<double>(total_);
    }

    auto TransferSequence::HasAllChunks() const noexcept -> bool {
        return next_ == total_;
    }

    auto TransferSequence::State() const noexcept -> v1::TransferState {
        return state_;
    }

    auto TransferSequence::MakeTerminal(v1::TransferState state) const -> v1::CipherFragment {
        v1::CipherFragment fragment;
        fragment.set_chat_id(chat_id_);
        fragment.set_transfer_id(transfer_id_);
        fragment.set_chunk_index(next_);
        fragment.set_total_chunks(total_);
        fragment.set_state(state);
        return fragment;
    }

    // Примечание: sequence_ инициализируется первым и гарантирует, что total_ <= MAX_CIPHER_CHUNKS,
    // поэтому reserve() защищён от подделки огромного total_chunks для OOM-атаки.
    FragmentAssembler::FragmentAssembler(
        const v1::CipherFragment &first,
        std::size_t expected_iv_size
    ) : sequence_(first, expected_iv_size) {
        if (first.total_chunks() > 1) {
            packet_.ciphertext.reserve((first.total_chunks() - 1) * CIPHER_CHUNK_BYTES);
        }
    }

    auto FragmentAssembler::Push(const v1::CipherFragment &fragment) -> bool {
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

    auto FragmentAssembler::Progress() const noexcept -> double {
        return sequence_.Progress();
    }

    auto FragmentAssembler::State() const noexcept -> v1::TransferState {
        return sequence_.State();
    }

    auto FragmentAssembler::TakePacket() && -> CipherPacket {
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
            const auto chunk_len = std::min(CIPHER_CHUNK_BYTES, size - offset);
            fragment.set_chunk_index(offset / CIPHER_CHUNK_BYTES);
            fragment.set_ciphertext(packet.ciphertext.data() + offset, chunk_len);
            const auto progress = static_cast<double>(fragment.chunk_index() + 1) /
                                  static_cast<double>(fragment.total_chunks());
            if (!write(fragment, progress)) {
                return false;
            }
            fragment.clear_iv();
        }
        return true;
    }

} // namespace krypton::api
