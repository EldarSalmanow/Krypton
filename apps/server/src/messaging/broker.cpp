#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/time.h>
#endif

#include <krypton/messaging/broker.h>
#include <krypton/server/error.h>

#include <rabbitmq-c/amqp.h>
#include <rabbitmq-c/tcp_socket.h>

#include <spdlog/spdlog.h>

#include <utility>


namespace krypton::server::messaging {

    namespace {

        constexpr amqp_channel_t kChannel = 1;
        constexpr timeval kRpcTimeout{8, 0};
        constexpr int kConsumerHeartbeatSec = 30;
        constexpr std::size_t kMaxMessageBytes = 2 * 1024 * 1024;

        amqp_bytes_t toAmqpBytes(std::string_view text) noexcept {
            return {
                .len = text.size(),
                .bytes = const_cast<char *>(text.data())
            };
        }

        std::string fromAmqpBytes(amqp_bytes_t bytes) {
            if (!bytes.len || !bytes.bytes) {
                return {};
            }
            return std::string(static_cast<const char *>(bytes.bytes), bytes.len);
        }

        timeval toTimeval(std::chrono::milliseconds duration) noexcept {
            return {
                static_cast<long>(duration.count() / 1000),
                static_cast<long>((duration.count() % 1000) * 1000)
            };
        }

        void checkAmqpStatus(int status, const char *operation) {
            if (status != AMQP_STATUS_OK) {
                spdlog::warn("{}: {}", operation, amqp_error_string2(status));
                throw Error(ErrorCode::Unavailable, operation);
            }
        }

        void checkAmqpReply(amqp_rpc_reply_t reply, const char *operation) {
            if (reply.reply_type == AMQP_RESPONSE_NORMAL) {
                return;
            }
            if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION) {
                checkAmqpStatus(reply.library_error, operation);
            }
            if (reply.reply_type == AMQP_RESPONSE_SERVER_EXCEPTION) {
                amqp_bytes_t text{};
                if (reply.reply.id == AMQP_CHANNEL_CLOSE_METHOD) {
                    text = static_cast<const amqp_channel_close_t *>(reply.reply.decoded)->reply_text;
                } else if (reply.reply.id == AMQP_CONNECTION_CLOSE_METHOD) {
                    text = static_cast<const amqp_connection_close_t *>(reply.reply.decoded)->reply_text;
                }
                if (text.len > 0) {
                    spdlog::warn("{}: {}", operation, std::string_view(static_cast<const char *>(text.bytes), text.len));
                }
            }
            throw Error(ErrorCode::Unavailable, operation);
        }

        class AmqpConnection {
        public:
            AmqpConnection(
                const config::BrokerConfig &cfg,
                std::string_view queueName,
                int heartbeatSec
            ) {
                handle_ = amqp_new_connection();

                amqp_socket_t *socket = handle_ ? amqp_tcp_socket_new(handle_) : nullptr;

                if (!socket) {
                    close();

                    throw Error(ErrorCode::Unavailable, "Can`t create RabbitMQ socket");
                }

                try {
                    checkAmqpStatus(amqp_set_handshake_timeout(handle_, &kRpcTimeout), "Timeout handshake RabbitMQ");
                    checkAmqpStatus(amqp_set_rpc_timeout(handle_, &kRpcTimeout), "Timeout RPC RabbitMQ");
                    checkAmqpStatus(
                        amqp_socket_open_noblock(socket, cfg.host.c_str(), cfg.port, &kRpcTimeout),
                        "Can`t connect to RabbitMQ");

                    checkAmqpReply(
                        amqp_login(
                            handle_,
                            cfg.vhost.c_str(),
                            AMQP_DEFAULT_MAX_CHANNELS,
                            AMQP_DEFAULT_FRAME_SIZE,
                            heartbeatSec,
                            AMQP_SASL_METHOD_PLAIN,
                            cfg.username.c_str(),
                            cfg.password.c_str()),
                        "Can`t authorize in RabbitMQ");

                    amqp_channel_open(handle_, kChannel);
                    checkAmqpReply(amqp_get_rpc_reply(handle_), "Can`t open channel in RabbitMQ");

                    amqp_table_t args = amqp_empty_table;
                    amqp_table_entry_t quorumArg{
                        .key = toAmqpBytes("x-queue-type"),
                        .value = {.kind = AMQP_FIELD_KIND_UTF8, .value = {.bytes = toAmqpBytes("quorum")}}
                    };
                    if (cfg.use_quorum_queues) {
                        args = {.num_entries = 1, .entries = &quorumArg};
                    }

                    amqp_queue_declare(handle_, kChannel, toAmqpBytes(queueName), false, true, false, false, args);
                    checkAmqpReply(amqp_get_rpc_reply(handle_), "Can`t declare RabbitMQ queue");
                } catch (...) {
                    close();

                    throw;
                }
            }

            ~AmqpConnection() {
                close();
            }

            AmqpConnection(const AmqpConnection &) = delete;
            AmqpConnection &operator=(const AmqpConnection &) = delete;

            amqp_connection_state_t get() const noexcept { return handle_; }

        private:
            void close() noexcept {
                if (handle_) {
                    amqp_destroy_connection(handle_);

                    handle_ = nullptr;
                }
            }

            amqp_connection_state_t handle_ = nullptr;
        };

        class RabbitProducer final : public IMessageProducer {
        public:
            RabbitProducer(const config::BrokerConfig &cfg, std::string queueName)
                : queueName_(std::move(queueName))
                , conn_(cfg, queueName_, AMQP_DEFAULT_HEARTBEAT)
            {
                amqp_confirm_select(conn_.get(), kChannel);
                checkAmqpReply(amqp_get_rpc_reply(conn_.get()), "Не удалось включить publisher confirms");
            }

            void publish(const BrokerMessage &message) override {
                amqp_basic_properties_t props{};
                props._flags = AMQP_BASIC_DELIVERY_MODE_FLAG;
                props.delivery_mode = 2; // сохранять на диск до доставки
                if (!message.correlationId.empty()) {
                    props._flags |= AMQP_BASIC_CORRELATION_ID_FLAG;
                    props.correlation_id = toAmqpBytes(message.correlationId);
                }

                amqp_maybe_release_buffers(conn_.get());
                checkAmqpStatus(
                    amqp_basic_publish(
                        conn_.get(),
                        kChannel,
                        amqp_empty_bytes,
                        toAmqpBytes(queueName_),
                        false,
                        false,
                        &props,
                        toAmqpBytes(message.payload)),
                    "Ошибка отправки сообщения в RabbitMQ");

                amqp_publisher_confirm_t confirm{};
                checkAmqpReply(
                    amqp_publisher_confirm_wait(conn_.get(), &kRpcTimeout, &confirm),
                    "RabbitMQ не подтвердил приём сообщения");

                if (confirm.method != AMQP_BASIC_ACK_METHOD) {
                    throw Error(ErrorCode::Unavailable, "RabbitMQ отклонил публикацию сообщения");
                }
            }

        private:
            std::string queueName_;
            AmqpConnection conn_;
        };

        class RabbitConsumer final : public IMessageConsumer {
        public:
            RabbitConsumer(const config::BrokerConfig &cfg, std::string_view queueName)
                : conn_(cfg, queueName, kConsumerHeartbeatSec)
            {
                amqp_basic_qos(conn_.get(), kChannel, 0, 1, false);
                checkAmqpReply(amqp_get_rpc_reply(conn_.get()), "Не удалось настроить prefetch RabbitMQ");

                amqp_basic_consume(
                    conn_.get(),
                    kChannel,
                    toAmqpBytes(queueName),
                    amqp_empty_bytes,
                    false,
                    false,
                    false,
                    amqp_empty_table);
                checkAmqpReply(amqp_get_rpc_reply(conn_.get()), "Не удалось подписаться на очередь RabbitMQ");
            }

            std::optional<BrokerDelivery> poll(std::chrono::milliseconds timeout) override {
                const timeval waitTimeout = toTimeval(timeout);
                amqp_maybe_release_buffers(conn_.get());

                amqp_envelope_t envelope{};
                const amqp_rpc_reply_t reply = amqp_consume_message(conn_.get(), &envelope, &waitTimeout, 0);

                if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION &&
                    reply.library_error == AMQP_STATUS_TIMEOUT) {
                    return std::nullopt;
                }
                checkAmqpReply(reply, "Ошибка чтения сообщения из RabbitMQ");

                // Гарантированно освобождаем внутренние буферы конверта при выходе из функции
                struct EnvelopeGuard {
                    amqp_envelope_t *env;
                    ~EnvelopeGuard() { amqp_destroy_envelope(env); }
                } guard{&envelope};

                if (envelope.message.body.len > kMaxMessageBytes) {
                    spdlog::warn("Отброшено слишком большое сообщение RabbitMQ ({} байт)", envelope.message.body.len);
                    discard(envelope.delivery_tag);
                    return std::nullopt;
                }

                std::string correlationId;
                if (envelope.message.properties._flags & AMQP_BASIC_CORRELATION_ID_FLAG) {
                    correlationId = fromAmqpBytes(envelope.message.properties.correlation_id);
                }

                return BrokerDelivery{
                    envelope.delivery_tag,
                    BrokerMessage{fromAmqpBytes(envelope.message.body), std::move(correlationId)}
                };
            }

            void ack(std::uint64_t deliveryTag) override {
                checkAmqpStatus(
                    amqp_basic_ack(conn_.get(), kChannel, deliveryTag, false),
                    "Ошибка подтверждения сообщения RabbitMQ");
            }

            void discard(std::uint64_t deliveryTag) override {
                checkAmqpStatus(
                    amqp_basic_reject(conn_.get(), kChannel, deliveryTag, 0),
                    "Ошибка отклонения сообщения RabbitMQ");
            }

            void requeue(std::uint64_t deliveryTag) override {
                checkAmqpStatus(
                    amqp_basic_reject(conn_.get(), kChannel, deliveryTag, 1),
                    "Ошибка возврата сообщения в очередь RabbitMQ");
            }

        private:
            AmqpConnection conn_;
        };

    } // namespace

    RabbitBroker::RabbitBroker(
        config::BrokerConfig config
    ) : config_(std::move(config)) {}

    auto RabbitBroker::openProducer(
        std::string_view queueName
    ) -> std::unique_ptr<IMessageProducer> {
        return std::make_unique<RabbitProducer>(config_, std::string(queueName));
    }

    auto RabbitBroker::openConsumer(
        std::string_view queueName
    ) -> std::unique_ptr<IMessageConsumer> {
        return std::make_unique<RabbitConsumer>(config_, queueName);
    }

} // namespace krypton::server::messaging
