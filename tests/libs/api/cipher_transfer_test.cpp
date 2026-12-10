#include <krypton/api/protocol.h>
#include <krypton/api/transfer.h>

#include <gtest/gtest.h>


namespace krypton::api {

    TEST(CipherTransferTest, AssemblesPacketAfterCompletion) {
        const CipherPacket packet{{'i', 'v'}, std::vector<std::uint8_t>(CIPHER_CHUNK_BYTES + 3, 'x')};
        std::vector<v1::CipherFragment> fragments;
        ASSERT_TRUE(WriteCipherFragments("chat", "transfer", packet, [&](const auto &fragment, double) {
            fragments.push_back(fragment);
            return true;
        }));
        ASSERT_EQ(fragments.size(), 2);

        TransferSequence upload(fragments.front(), packet.iv.size());
        FragmentAssembler download(fragments.front(), packet.iv.size());
        EXPECT_FALSE(download.Push(fragments.back()));
        ASSERT_TRUE(download.Push(fragments.front()));
        ASSERT_TRUE(upload.Push(fragments.front()));
        EXPECT_FALSE(download.Push(upload.MakeTerminal(v1::TRANSFER_COMPLETED)));
        ASSERT_TRUE(upload.Push(fragments.back()));
        ASSERT_TRUE(download.Push(fragments.back()));
        ASSERT_TRUE(download.Push(upload.MakeTerminal(v1::TRANSFER_COMPLETED)));
        EXPECT_EQ(download.State(), v1::TRANSFER_COMPLETED);

        const auto assembled = std::move(download).TakePacket();
        EXPECT_EQ(assembled.iv, packet.iv);
        EXPECT_EQ(assembled.ciphertext, packet.ciphertext);
    }

    TEST(CipherTransferTest, RejectsInvalidIvAndDataAfterAbort) {
        v1::CipherFragment data;
        data.set_total_chunks(2);
        data.set_iv("iv");
        data.set_ciphertext("data");

        EXPECT_THROW(TransferSequence(data, 4), std::invalid_argument);
        TransferSequence upload(data, 2);
        ASSERT_TRUE(upload.Push(data));
        data.set_chunk_index(1);
        EXPECT_FALSE(upload.Push(data));
        ASSERT_TRUE(upload.Push(upload.MakeTerminal(v1::TRANSFER_ABORTED)));
        data.clear_iv();
        EXPECT_FALSE(upload.Push(data));
    }

    TEST(CipherTransferTest, RequiresDataAtTheStart) {
        v1::CipherFragment first;
        first.set_total_chunks(1);
        first.set_state(v1::TRANSFER_ABORTED);

        EXPECT_FALSE(IsFirstCipherFragment(first));
        EXPECT_THROW(TransferSequence(first, 0), std::invalid_argument);
    }

} // namespace krypton::api
