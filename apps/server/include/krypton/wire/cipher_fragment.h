#ifndef KRYPTON_CIPHER_FRAGMENT_H
#define KRYPTON_CIPHER_FRAGMENT_H

#include <krypton/server/models.h>

#include "chat.pb.h"


namespace krypton::server {

    inline auto ReadFragment(
        const api::v1::CipherFragment &fragment
    ) -> CipherFragment {
        return {
            fragment.chat_id(), fragment.transfer_id(), fragment.chunk_index(), fragment.total_chunks(),
            fragment.iv(), fragment.ciphertext(), static_cast<TransferState>(fragment.state())
        };
    }

    inline auto WriteFragment(
        const CipherFragment &fragment,
        api::v1::CipherFragment &output
    ) -> void {
        output.set_chat_id(fragment.chat_id);
        output.set_transfer_id(fragment.transfer_id);
        output.set_chunk_index(fragment.chunk_index);
        output.set_total_chunks(fragment.total_chunks);
        output.set_iv(fragment.iv);
        output.set_ciphertext(fragment.ciphertext);
        output.set_state(static_cast<api::v1::TransferState>(fragment.state));
    }

} // namespace krypton::server

#endif //KRYPTON_CIPHER_FRAGMENT_H
