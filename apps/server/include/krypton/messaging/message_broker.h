#ifndef KRYPTON_SERVER_MESSAGE_BROKER_H
#define KRYPTON_SERVER_MESSAGE_BROKER_H

#include <krypton/config/config.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>


namespace krypton::server::events {

    struct BrokerMessage {
        std::string payload;
        std::string correlation_id;
    };

    struct BrokerDelivery {
        std::uint64_t tag = 0;
        BrokerMessage message;
    };

    class IMessageProducer {
    public:
        virtual ~IMessageProducer() = default;

    public:
        virtual auto Publish(
            const BrokerMessage &message
        ) -> void = 0;
    };

    class IMessageConsumer {
    public:
        virtual ~IMessageConsumer() = default;

    public:
        virtual auto Poll(
            std::chrono::milliseconds timeout
        ) -> std::optional<BrokerDelivery> = 0;

        virtual auto Ack(
            std::uint64_t tag
        ) -> void = 0;

        virtual auto Reject(std::uint64_t tag) -> void = 0;
    };

    class IMessageBroker {
    public:
        virtual ~IMessageBroker() = default;

    public:
        virtual auto OpenProducer(
            std::string_view queue
        ) -> std::unique_ptr<IMessageProducer> = 0;

        virtual auto OpenConsumer(
            std::string_view queue
        ) -> std::unique_ptr<IMessageConsumer> = 0;
    };

    class RabbitBroker final : public IMessageBroker {
    public:
        explicit RabbitBroker(
            config::BrokerConfig config
        );

    public:
        auto OpenProducer(std::string_view queue) -> std::unique_ptr<IMessageProducer> override;
        auto OpenConsumer(std::string_view queue) -> std::unique_ptr<IMessageConsumer> override;

    private:
        config::BrokerConfig config_;
    };

} // namespace krypton::server::events

#endif //KRYPTON_SERVER_MESSAGE_BROKER_H
