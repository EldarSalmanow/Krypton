#ifndef KRYPTON_BROKER_H
#define KRYPTON_BROKER_H

#include <krypton/config/config.h>
#include <krypton/server/models.h>

#include <chrono>
#include <memory>
#include <optional>


namespace krypton::server::events {

    struct Delivery {
        std::uint64_t tag;
        std::string connection_id;
        CipherFragment fragment;
    };

    class IPublisher {
    public:
        virtual ~IPublisher() = default;

        virtual auto Publish(
            const CipherFragment &fragment,
            const std::string &connection_id
        ) -> void = 0;
    };

    class IConsumer {
    public:
        virtual ~IConsumer() = default;

        virtual auto Next(
            std::chrono::milliseconds timeout
        ) -> std::optional<Delivery> = 0;
        virtual auto Acknowledge(
            std::uint64_t tag
        ) -> void = 0;
    };

    class ICipherBroker {
    public:
        virtual ~ICipherBroker() = default;

        virtual auto OpenPublisher(
            const std::string &recipient_id
        ) -> std::unique_ptr<IPublisher> = 0;
        virtual auto OpenConsumer(
            const std::string &recipient_id
        ) -> std::unique_ptr<IConsumer> = 0;
    };

    class RabbitBroker final : public ICipherBroker {
    public:
        explicit RabbitBroker(
            config::BrokerConfig config
        );
        auto OpenPublisher(
            const std::string &recipient_id
        ) -> std::unique_ptr<IPublisher> override;
        auto OpenConsumer(
            const std::string &recipient_id
        ) -> std::unique_ptr<IConsumer> override;

    private:
        config::BrokerConfig config_;
    };

} // namespace krypton::server::events

#endif //KRYPTON_BROKER_H
