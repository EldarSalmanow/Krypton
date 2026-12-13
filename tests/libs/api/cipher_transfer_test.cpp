#include <krypton/api/cipher.h>
#include <krypton/api/transfer.h>

#include <gtest/gtest.h>

#include <stdexcept>


namespace krypton::api {

    namespace {

        constexpr auto kChatId = "35a1f8a2-7015-48ca-a819-4e07be35f035";
        constexpr auto kTransferId = "d6b07d45-717c-4562-a301-45aec323fe96";

        auto FirstFragment() -> v1::Fragment {
            v1::Fragment fragment;
            fragment.set_chat_id(kChatId);
            fragment.set_transfer_id(kTransferId);
            fragment.set_count(1);
            fragment.set_iv("iv");
            fragment.set_data("data");

            return fragment;
        }

    } // namespace

    TEST(TransferTest, RoundTrip) {
        const EncryptedData original{{1, 2}, std::vector<std::uint8_t>(FRAGMENT_SIZE + 3, 0xff)};
        TransferWriter writer(kChatId, kTransferId, original);
        TransferReader server(original.iv.size());
        TransferReader receiver(original.iv.size());

        EXPECT_FALSE(receiver.IsComplete());
        EXPECT_DOUBLE_EQ(receiver.Progress(), 0.0);
        EXPECT_EQ(writer.Total(), 2);

        EncryptedData result;
        v1::Fragment fragment;
        fragment.set_type(v1::ABORT);

        ASSERT_TRUE(writer.Next(fragment));
        EXPECT_EQ(fragment.type(), v1::DATA);
        EXPECT_EQ(fragment.index(), 0);
        EXPECT_EQ(fragment.data().size(), FRAGMENT_SIZE);
        EXPECT_EQ(fragment.iv().size(), original.iv.size());

        server.Read(fragment);
        receiver.Read(fragment, result);
        EXPECT_DOUBLE_EQ(writer.Progress(), 0.5);
        EXPECT_DOUBLE_EQ(receiver.Progress(), 0.5);

        ASSERT_TRUE(writer.Next(fragment));
        EXPECT_EQ(fragment.index(), 1);
        EXPECT_EQ(fragment.data().size(), 3);
        EXPECT_TRUE(fragment.iv().empty());

        server.Read(fragment);
        receiver.Read(fragment, result);

        EXPECT_FALSE(writer.Next(fragment));
        EXPECT_TRUE(writer.IsComplete());
        EXPECT_TRUE(server.IsComplete());
        EXPECT_TRUE(receiver.IsComplete());
        EXPECT_DOUBLE_EQ(receiver.Progress(), 1.0);
        EXPECT_EQ(receiver.Id(), kTransferId);
        EXPECT_EQ(receiver.ChatId(), kChatId);
        EXPECT_EQ(result.iv, original.iv);
        EXPECT_EQ(result.data, original.data);
        EXPECT_THROW(server.Read(fragment), std::invalid_argument);
    }

    TEST(TransferTest, SingleFragmentWithoutIv) {
        v1::CipherSettings settings;
        settings.set_algorithm(v1::CIPHER_ALGORITHM_RC6);
        settings.set_mode(v1::CIPHER_MODE_ECB);
        settings.set_padding(v1::PADDING_MODE_PKCS7);

        const EncryptedData original{{}, std::vector<std::uint8_t>(FRAGMENT_SIZE, 0)};
        TransferWriter writer(kChatId, kTransferId, original);
        TransferReader reader(IvSize(settings));
        EncryptedData result{{1}, {2}};
        v1::Fragment fragment;

        ASSERT_TRUE(writer.Next(fragment));
        EXPECT_EQ(fragment.count(), 1);
        reader.Read(fragment, result);

        EXPECT_TRUE(reader.IsComplete());
        EXPECT_TRUE(result.iv.empty());
        EXPECT_EQ(result.data, original.data);
        EXPECT_FALSE(writer.Next(fragment));
    }

    TEST(TransferTest, ChecksSizeLimits) {
        EncryptedData original;
        EXPECT_THROW(TransferWriter(kChatId, kTransferId, original), std::invalid_argument);

        original.data.resize(MAX_DATA_SIZE + 1);
        EXPECT_THROW(TransferWriter(kChatId, kTransferId, original), std::invalid_argument);

        original.data.resize(MAX_DATA_SIZE);
        TransferWriter writer(kChatId, kTransferId, original);
        TransferReader reader(0);
        v1::Fragment fragment;

        while (writer.Next(fragment)) {
            reader.Read(fragment);
        }

        EXPECT_TRUE(reader.IsComplete());
        EXPECT_EQ(reader.Processed(), MAX_FRAGMENTS);
    }

    TEST(TransferTest, RejectsInvalidFirstFragment) {
        TransferReader reader(2);
        auto fragment = FirstFragment();

        fragment.set_type(v1::ABORT);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_type(static_cast<v1::FragmentType>(42));
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_type(v1::DATA);

        fragment.set_index(1);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_index(0);

        fragment.clear_iv();
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_iv("iv");

        fragment.set_chat_id("invalid");
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_chat_id(kChatId);
        fragment.set_transfer_id("invalid");
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_transfer_id(kTransferId);

        EXPECT_EQ(reader.Processed(), 0);
        reader.Read(fragment);
        EXPECT_TRUE(reader.IsComplete());
    }

    TEST(TransferTest, RejectsInvalidCountAndSize) {
        TransferReader reader(2);
        auto fragment = FirstFragment();

        fragment.set_count(2);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_count(1);
        fragment.clear_data();
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.mutable_data()->resize(FRAGMENT_SIZE + 1);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);

        fragment.mutable_data()->resize(FRAGMENT_SIZE);
        fragment.set_count(0);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_count(MAX_FRAGMENTS + 1);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);

        EXPECT_EQ(reader.Total(), 0);
        EXPECT_FALSE(reader.IsComplete());
    }

    TEST(TransferTest, RejectsDuplicateSkippedOrUnrelatedFragments) {
        TransferReader reader(2);
        auto fragment = FirstFragment();
        fragment.set_count(3);
        fragment.mutable_data()->resize(FRAGMENT_SIZE);
        reader.Read(fragment);

        fragment.clear_iv();
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_index(2);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_index(1);

        fragment.set_iv("iv");
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.clear_iv();

        fragment.set_chat_id(kTransferId);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_chat_id(kChatId);
        fragment.set_transfer_id(kChatId);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);
        fragment.set_transfer_id(kTransferId);
        fragment.set_count(2);
        EXPECT_THROW(reader.Read(fragment), std::invalid_argument);

        EXPECT_EQ(reader.Processed(), 1);
        EXPECT_FALSE(reader.IsComplete());
    }

} // namespace krypton::api
