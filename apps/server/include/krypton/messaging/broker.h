#ifndef KRYPTON_SERVER_BROKER_H
#define KRYPTON_SERVER_BROKER_H

#include <krypton/config/config.h>


namespace krypton::server::messaging {

    struct BrokerMessage {
        std::string payload;
        std::string correlationId;
    };

    struct BrokerDelivery {
        std::uint64_t deliveryTag = 0;
        BrokerMessage message;
    };

    class IMessageProducer {
    public:
        virtual ~IMessageProducer() = default;

    public:
        virtual auto publish(
            const BrokerMessage &message
        ) -> void = 0;
    };

    class IMessageConsumer {
    public:
        virtual ~IMessageConsumer() = default;

    public:
        virtual auto poll(
            std::chrono::milliseconds timeout
        ) -> std::optional<BrokerDelivery> = 0;

        virtual auto ack(
            std::uint64_t deliveryTag
        ) -> void = 0;

        virtual auto discard(
            std::uint64_t deliveryTag
        ) -> void = 0;

        virtual auto requeue(
            std::uint64_t deliveryTag
        ) -> void = 0;
    };

    class IMessageBroker {
    public:
        virtual ~IMessageBroker() = default;

    public:
        virtual auto openProducer(
            std::string_view queueName
        ) -> std::unique_ptr<IMessageProducer> = 0;

        virtual auto openConsumer(
            std::string_view queueName
        ) -> std::unique_ptr<IMessageConsumer> = 0;
    };

    class RabbitBroker : public IMessageBroker {
    public:
        explicit RabbitBroker(
            config::BrokerConfig config
        );

    public:
        auto openProducer(
            std::string_view queueName
        ) -> std::unique_ptr<IMessageProducer> override;

        auto openConsumer(
            std::string_view queueName
        ) -> std::unique_ptr<IMessageConsumer> override;

    private:
        config::BrokerConfig config_;
    };

} // namespace krypton::server::messaging

#endif //KRYPTON_SERVER_BROKER_H
