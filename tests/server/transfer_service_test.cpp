#include <krypton/services/transfer_service.h>

#include <krypton/api/transfer.h>
#include <krypton/server/error.h>

#include <gtest/gtest.h>

#include <deque>


namespace krypton::server::services {

    namespace {

        constexpr auto kChatId = "35a1f8a2-7015-48ca-a819-4e07be35f035";
        constexpr auto kTransferId = "d6b07d45-717c-4562-a301-45aec323fe96";

        class Chats final : public repositories::ChatRepository {
        public:
            Chats() : ChatRepository(nullptr) {
                room.id = kChatId;
                room.creator.user.id = "sender";
                room.creator.connection_id = "first";
                room.peer.user.id = "recipient";
                room.peer.connection_id = "second";
                room.cipher.set_algorithm(api::v1::CIPHER_ALGORITHM_RC6);
                room.cipher.set_mode(api::v1::CIPHER_MODE_ECB);
                room.cipher.set_padding(api::v1::PADDING_MODE_PKCS7);
            }

            auto Find(const User &, const std::string &chat_id) -> std::optional<ChatRoom> override {
                EXPECT_EQ(chat_id, room.id);
                return room;
            }

            ChatRoom room;
        };

        struct Queue {
            std::deque<messaging::BrokerDelivery> deliveries;
            std::vector<std::uint64_t> acknowledged;
            std::vector<std::uint64_t> discarded;
            std::vector<std::uint64_t> requeued;
        };

        class Producer final : public messaging::IMessageProducer {
        public:
            explicit Producer(Queue &queue) : queue_(queue) {}

            auto Publish(const messaging::BrokerMessage &message) -> void override {
                queue_.deliveries.push_back({queue_.deliveries.size() + 1, message});
            }

        private:
            Queue &queue_;
        };

        class Consumer final : public messaging::IMessageConsumer {
        public:
            explicit Consumer(Queue &queue) : queue_(queue) {}

            auto Poll(std::chrono::milliseconds) -> std::optional<messaging::BrokerDelivery> override {
                if (queue_.deliveries.empty()) {
                    return std::nullopt;
                }

                auto delivery = std::move(queue_.deliveries.front());
                queue_.deliveries.pop_front();
                return delivery;
            }

            auto Ack(std::uint64_t tag) -> void override {
                queue_.acknowledged.push_back(tag);
            }

            auto Discard(std::uint64_t tag) -> void override {
                queue_.discarded.push_back(tag);
            }

            auto Requeue(std::uint64_t tag) -> void override {
                queue_.requeued.push_back(tag);
            }

        private:
            Queue &queue_;
        };

        class Broker final : public messaging::IMessageBroker {
        public:
            auto OpenProducer(std::string_view name) -> std::unique_ptr<messaging::IMessageProducer> override {
                EXPECT_EQ(name, "krypton.v1.transfer.recipient");
                return std::make_unique<Producer>(queue);
            }

            auto OpenConsumer(std::string_view name) -> std::unique_ptr<messaging::IMessageConsumer> override {
                EXPECT_EQ(name, "krypton.v1.transfer.recipient");
                return std::make_unique<Consumer>(queue);
            }

            Queue queue;
        };

        class TransferServiceTest : public testing::Test {
        protected:
            std::shared_ptr<Chats> chats = std::make_shared<Chats>();
            std::shared_ptr<Broker> broker = std::make_shared<Broker>();
            TransferService service{chats, broker};
            Session sender{chats->room.creator.user, "token"};
            Session recipient{chats->room.peer.user, "token"};
            api::EncryptedData data{{}, std::vector<std::uint8_t>(api::FRAGMENT_SIZE + 1, 42)};
            api::TransferWriter writer{kChatId, kTransferId, data};

            auto CheckAbort() -> void {
                const auto &deliveries = broker->queue.deliveries;
                ASSERT_EQ(deliveries.size(), 2);

                api::v1::Fragment abort;
                ASSERT_TRUE(abort.ParseFromString(deliveries.back().message.payload));
                EXPECT_EQ(abort.type(), api::v1::ABORT);
                EXPECT_EQ(abort.chat_id(), kChatId);
                EXPECT_EQ(abort.transfer_id(), kTransferId);
                EXPECT_TRUE(abort.data().empty());
                EXPECT_EQ(deliveries.back().message.correlation_id, "second");
            }
        };

    } // namespace

    TEST_F(TransferServiceTest, PublishesLastFragmentOnlyAfterEndOfStream) {
        service.Upload(sender, [&] (auto &fragment) {
            if (writer.IsComplete()) {
                EXPECT_EQ(broker->queue.deliveries.size(), 1);
            }

            return writer.Next(fragment);
        });

        ASSERT_EQ(broker->queue.deliveries.size(), 2);
        api::EncryptedData received;
        api::TransferReader reader(0);

        for (const auto &delivery : broker->queue.deliveries) {
            EXPECT_EQ(delivery.message.correlation_id, "second");
            api::v1::Fragment fragment;
            ASSERT_TRUE(fragment.ParseFromString(delivery.message.payload));
            reader.Read(fragment, received);
        }

        EXPECT_TRUE(reader.IsComplete());
        EXPECT_EQ(received.data, data.data);
    }

    TEST_F(TransferServiceTest, RejectsEmptyStreamAndClientAbort) {
        EXPECT_THROW(service.Upload(sender, [] (auto &) { return false; }), Error);
        EXPECT_THROW(service.Upload(sender, [&] (auto &fragment) {
            fragment.set_chat_id(kChatId);
            fragment.set_type(api::v1::ABORT);
            return true;
        }), std::invalid_argument);
        EXPECT_TRUE(broker->queue.deliveries.empty());
    }

    TEST_F(TransferServiceTest, AbortsIncompleteStream) {
        EXPECT_THROW(service.Upload(sender, [&] (auto &fragment) {
            return writer.Processed() == 0 && writer.Next(fragment);
        }), Error);
        CheckAbort();
    }

    TEST_F(TransferServiceTest, AbortsOnExtraFragment) {
        EXPECT_THROW(service.Upload(sender, [&] (auto &fragment) {
            return writer.IsComplete() || writer.Next(fragment);
        }), Error);
        CheckAbort();
    }

    TEST_F(TransferServiceTest, AbortsOnConnectionChange) {
        EXPECT_THROW(service.Upload(sender, [&] (auto &fragment) {
            if (writer.IsComplete()) {
                chats->room.peer.connection_id = "new";
            }

            return writer.Next(fragment);
        }), Error);
        CheckAbort();
    }

    TEST_F(TransferServiceTest, AbortsOnCancellation) {
        EXPECT_THROW(service.Upload(sender, [&] (auto &fragment) {
            if (writer.Processed() > 0) {
                throw Error(ErrorCode::Cancelled, "Cancelled");
            }

            return writer.Next(fragment);
        }), Error);
        CheckAbort();
    }

    TEST_F(TransferServiceTest, DiscardsMalformedSkipsStaleAndRequeuesFailedWrite) {
        service.Upload(sender, [&] (auto &fragment) { return writer.Next(fragment); });

        auto &queue = broker->queue;
        auto stale = queue.deliveries.front().message;
        stale.correlation_id = "old";
        queue.deliveries.push_front({3, stale});
        queue.deliveries.push_front({4, {"invalid", "second"}});

        bool ready = false;
        int writes = 0;
        service.Receive(recipient, [&] { ready = true; }, [&] (bool has_data) {
            EXPECT_TRUE(ready);
            if (!has_data) {
                throw std::logic_error("Unexpected poll");
            }
        }, [&] (const auto &fragment) {
            ++writes;
            return fragment.index() == 0;
        });

        EXPECT_EQ(writes, 2);
        EXPECT_EQ(queue.discarded, (std::vector<std::uint64_t>{4}));
        EXPECT_EQ(queue.acknowledged, (std::vector<std::uint64_t>{3, 1}));
        EXPECT_EQ(queue.requeued, (std::vector<std::uint64_t>{2}));
    }

} // namespace krypton::server::services
