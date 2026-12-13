#ifndef KRYPTON_SERVER_BROKER_H
#define KRYPTON_SERVER_BROKER_H

#include <krypton/config/config.h>


namespace krypton::server::messaging {

    struct BrokerMessage {
        std::string payload;
        std::string correlation_id;
    };

    struct BrokerDelivery {
        std::uint64_t delivery_tag = 0;
        BrokerMessage message;
    };

    class IMessageProducer {
    public:
        virtual ~IMessageProducer();

    public:
        virtual auto Publish(
            const BrokerMessage &message
        ) -> void = 0;
    };

    class IMessageConsumer {
    public:
        virtual ~IMessageConsumer();

    public:
        virtual auto Poll(
            std::chrono::milliseconds timeout
        ) -> std::optional<BrokerDelivery> = 0;

        virtual auto Ack(
            std::uint64_t delivery_tag
        ) -> void = 0;

        virtual auto Discard(
            std::uint64_t delivery_tag
        ) -> void = 0;

        virtual auto Requeue(
            std::uint64_t delivery_tag
        ) -> void = 0;
    };

    class IMessageBroker {
    public:
        virtual ~IMessageBroker();

    public:
        virtual auto OpenProducer(
            std::string_view queue_name
        ) -> std::unique_ptr<IMessageProducer> = 0;

        virtual auto OpenConsumer(
            std::string_view queue_name
        ) -> std::unique_ptr<IMessageConsumer> = 0;
    };

    class RabbitBroker : public IMessageBroker {
    public:
        explicit RabbitBroker(
            config::BrokerConfig config
        );

    public:
        auto OpenProducer(
            std::string_view queue_name
        ) -> std::unique_ptr<IMessageProducer> override;

        auto OpenConsumer(
            std::string_view queue_name
        ) -> std::unique_ptr<IMessageConsumer> override;

    private:
        config::BrokerConfig config_;
    };

} // namespace krypton::server::messaging

#endif //KRYPTON_SERVER_BROKER_H
