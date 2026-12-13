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
        constexpr timeval kRpcTimeout {
            .tv_sec = 8,
            .tv_usec = 0
        };
        constexpr int kConsumerHeartbeatSec = 30;
        constexpr std::size_t kMaxMessageBytes = 2 * 1024 * 1024;

        auto ToAmqpBytes(
            std::string_view text
        ) noexcept -> amqp_bytes_t {
            return {
                .len = text.size(),
                .bytes = const_cast<char *>(text.data())
            };
        }

        auto FromAmqpBytes(
            amqp_bytes_t bytes
        ) -> std::string {
            if (!bytes.len || !bytes.bytes) {
                return {};
            }

            return std::string(static_cast<const char *>(bytes.bytes), bytes.len);
        }

        auto ToTimeval(
            std::chrono::milliseconds duration
        ) noexcept -> timeval {
            return {
                .tv_sec = static_cast<long>(duration.count() / 1000),
                .tv_usec = static_cast<long>((duration.count() % 1000) * 1000)
            };
        }

        auto CheckAmqpStatus(
            int status,
            const char *operation
        ) -> void {
            if (status != AMQP_STATUS_OK) {
                spdlog::warn("{}: {}", operation, amqp_error_string2(status));
                throw Error(ErrorCode::Unavailable, operation);
            }
        }

        auto CheckAmqpReply(
            amqp_rpc_reply_t reply,
            const char *operation
        ) -> void {
            if (reply.reply_type == AMQP_RESPONSE_NORMAL) {
                return;
            }
            if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION) {
                CheckAmqpStatus(reply.library_error, operation);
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
                const config::BrokerConfig &config,
                std::string_view queue_name,
                int heartbeat_seconds
            ) {
                handle_ = amqp_new_connection();

                amqp_socket_t *socket = handle_ ? amqp_tcp_socket_new(handle_) : nullptr;

                if (!socket) {
                    Close();

                    throw Error(ErrorCode::Unavailable, "Can`t create RabbitMQ socket");
                }

                try {
                    CheckAmqpStatus(
                        amqp_set_handshake_timeout(handle_, &kRpcTimeout),
                        "Timeout handshake RabbitMQ"
                    );

                    CheckAmqpStatus(
                        amqp_set_rpc_timeout(handle_, &kRpcTimeout),
                        "Timeout RPC RabbitMQ"
                    );

                    CheckAmqpStatus(
                        amqp_socket_open_noblock(socket, config.host.c_str(), config.port, &kRpcTimeout),
                        "Can`t connect to RabbitMQ"
                    );

                    CheckAmqpReply(
                        amqp_login(handle_, config.vhost.c_str(),
                                   AMQP_DEFAULT_MAX_CHANNELS, AMQP_DEFAULT_FRAME_SIZE, heartbeat_seconds,
                                   AMQP_SASL_METHOD_PLAIN, config.username.c_str(), config.password.c_str()),
                        "Can`t authorize in RabbitMQ"
                    );

                    amqp_channel_open(handle_, kChannel);

                    CheckAmqpReply(
                        amqp_get_rpc_reply(handle_),
                        "Can`t open channel in RabbitMQ"
                    );

                    amqp_table_t args = amqp_empty_table;

                    amqp_table_entry_t entries {
                        .key = ToAmqpBytes("x-queue-type"),
                        .value = {
                            .kind = AMQP_FIELD_KIND_UTF8,
                            .value = {
                                .bytes = ToAmqpBytes("quorum")
                            }
                        }
                    };

                    if (config.use_quorum_queues) {
                        args = {
                            .num_entries = 1,
                            .entries = &entries
                        };
                    }

                    amqp_queue_declare(handle_, kChannel, ToAmqpBytes(queue_name), false, true, false, false, args);

                    CheckAmqpReply(
                        amqp_get_rpc_reply(handle_),
                        "Can`t declare RabbitMQ queue"
                    );
                } catch (...) {
                    Close();

                    throw;
                }
            }

            AmqpConnection(const AmqpConnection &other) = delete;

        public:
            ~AmqpConnection() {
                Close();
            }

        public:
            auto Get() const noexcept -> amqp_connection_state_t {
                return handle_;
            }

        public:
            auto operator=(const AmqpConnection &other) -> AmqpConnection & = delete;

        private:
            auto Close() noexcept -> void {
                if (handle_) {
                    amqp_destroy_connection(handle_);

                    handle_ = nullptr;
                }
            }

        private:
            amqp_connection_state_t handle_ = nullptr;
        };

        class RabbitProducer : public IMessageProducer {
        public:
            RabbitProducer(
                const config::BrokerConfig &config,
                std::string queue_name
            ) : queue_name_(std::move(queue_name)),
                connection_(config, queue_name_, AMQP_DEFAULT_HEARTBEAT) {
                amqp_confirm_select(connection_.Get(), kChannel);

                CheckAmqpReply(
                    amqp_get_rpc_reply(connection_.Get()),
                    "Can`t enable publisher confirms"
                );
            }

        public:
            auto Publish(
                const BrokerMessage &message
            ) -> void override {
                amqp_basic_properties_t properties {};
                properties._flags = AMQP_BASIC_DELIVERY_MODE_FLAG;
                properties.delivery_mode = 2; // сохранять на диск до доставки
                if (!message.correlation_id.empty()) {
                    properties._flags |= AMQP_BASIC_CORRELATION_ID_FLAG;
                    properties.correlation_id = ToAmqpBytes(message.correlation_id);
                }

                amqp_maybe_release_buffers(connection_.Get());

                CheckAmqpStatus(
                    amqp_basic_publish(connection_.Get(), kChannel, amqp_empty_bytes, ToAmqpBytes(queue_name_),
                                       false, false, &properties, ToAmqpBytes(message.payload)),
                    "Error on publishing message in RabbitMQ"
                );

                amqp_publisher_confirm_t confirm{};

                CheckAmqpReply(
                    amqp_publisher_confirm_wait(connection_.Get(), &kRpcTimeout, &confirm),
                    "RabbitMQ not confirmed message publishing"
                );

                if (confirm.method != AMQP_BASIC_ACK_METHOD) {
                    throw Error(ErrorCode::Unavailable, "RabbitMQ rejected message publishing");
                }
            }

        private:
            std::string queue_name_;
            AmqpConnection connection_;
        };

        class RabbitConsumer : public IMessageConsumer {
        public:
            RabbitConsumer(
                const config::BrokerConfig &config,
                std::string_view queue_name
            ) : connection_(config, queue_name, kConsumerHeartbeatSec) {
                amqp_basic_qos(connection_.Get(), kChannel, 0, 1, false);

                CheckAmqpReply(
                    amqp_get_rpc_reply(connection_.Get()),
                    "Can`t configure prefetch RabbitMQ"
                );

                amqp_basic_consume(connection_.Get(), kChannel, ToAmqpBytes(queue_name), amqp_empty_bytes,
                                   false, false, false, amqp_empty_table);

                CheckAmqpReply(
                    amqp_get_rpc_reply(connection_.Get()),
                    "Can`t subscribe to RabbitMQ queue"
                );
            }

        public:
            auto Poll(
                std::chrono::milliseconds timeout
            ) -> std::optional<BrokerDelivery> override {
                const auto wait_timeout = ToTimeval(timeout);

                amqp_maybe_release_buffers(connection_.Get());

                amqp_envelope_t envelope {};

                const auto reply = amqp_consume_message(connection_.Get(), &envelope, &wait_timeout, 0);

                if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION &&
                    reply.library_error == AMQP_STATUS_TIMEOUT) {

                    return std::nullopt;
                }

                CheckAmqpReply(
                    reply,
                    "Error of reading message from RabbitMQ"
                );

                struct EnvelopeGuard {
                    ~EnvelopeGuard() {
                        amqp_destroy_envelope(envelope_);
                    }

                    amqp_envelope_t *envelope_;
                } guard {&envelope};

                if (envelope.message.body.len > kMaxMessageBytes) {
                    spdlog::warn("Discarded too long message from RabbitMQ ({} bytes)", envelope.message.body.len);

                    Discard(envelope.delivery_tag);

                    return std::nullopt;
                }

                std::string correlation_id;
                if (envelope.message.properties._flags & AMQP_BASIC_CORRELATION_ID_FLAG) {
                    correlation_id = FromAmqpBytes(envelope.message.properties.correlation_id);
                }

                return BrokerDelivery {
                    .delivery_tag = envelope.delivery_tag,
                    .message = BrokerMessage {
                        .payload = FromAmqpBytes(envelope.message.body),
                        .correlation_id = std::move(correlation_id)
                    }
                };
            }

            void Ack(std::uint64_t delivery_tag) override {
                CheckAmqpStatus(
                    amqp_basic_ack(connection_.Get(), kChannel, delivery_tag, false),
                    "Error of confirmation message from RabbitMQ"
                );
            }

            auto Discard(
                std::uint64_t delivery_tag
            ) -> void override {
                CheckAmqpStatus(
                    amqp_basic_reject(connection_.Get(), kChannel, delivery_tag, 0),
                    "Error of discarding message from RabbitMQ"
                );
            }

            auto Requeue(
                std::uint64_t delivery_tag
            ) -> void override {
                CheckAmqpStatus(
                    amqp_basic_reject(connection_.Get(), kChannel, delivery_tag, 1),
                    "Error of returning message in RabbitMQ queue"
                );
            }

        private:
            AmqpConnection connection_;
        };

    } // namespace

    IMessageProducer::~IMessageProducer() = default;

    IMessageConsumer::~IMessageConsumer() = default;

    IMessageBroker::~IMessageBroker() = default;

    RabbitBroker::RabbitBroker(
        config::BrokerConfig config
    ) : config_(std::move(config)) {}

    auto RabbitBroker::OpenProducer(
        std::string_view queue_name
    ) -> std::unique_ptr<IMessageProducer> {
        return std::make_unique<RabbitProducer>(config_, std::string(queue_name));
    }

    auto RabbitBroker::OpenConsumer(
        std::string_view queue_name
    ) -> std::unique_ptr<IMessageConsumer> {
        return std::make_unique<RabbitConsumer>(config_, queue_name);
    }

} // namespace krypton::server::messaging
