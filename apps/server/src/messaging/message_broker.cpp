#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/time.h>
#endif

#include <krypton/events/message_broker.h>
#include <krypton/server/error.h>

#include <rabbitmq-c/amqp.h>
#include <rabbitmq-c/tcp_socket.h>
#include <spdlog/spdlog.h>

#include <type_traits>
#include <utility>

namespace krypton::server::events {
    namespace {

        constexpr amqp_channel_t CHANNEL = 1;
        constexpr timeval OP_TIMEOUT{8, 0};
        constexpr int CONSUMER_HEARTBEAT_SEC = 30;
        constexpr std::size_t MAX_BODY_BYTES = 2 * 1024 * 1024;

        using AmqpConn = std::unique_ptr<
            std::remove_pointer_t<amqp_connection_state_t>,
            decltype(&amqp_destroy_connection)
        >;
        using AmqpEnvelope = std::unique_ptr<
            amqp_envelope_t,
            decltype(&amqp_destroy_envelope)
        >;

        auto ToBytes(std::string_view sv) noexcept -> amqp_bytes_t {
            return {sv.size(), const_cast<char *>(sv.data())};
        }

        auto FromBytes(amqp_bytes_t b) -> std::string {
            return b.len ? std::string(static_cast<const char *>(b.bytes), b.len) : std::string{};
        }

        auto CheckStatus(int status, const char *op) -> void {
            if (status != AMQP_STATUS_OK) {
                spdlog::warn("{}: {}", op, amqp_error_string2(status));
                throw Error(ErrorCode::Unavailable, op);
            }
        }

        auto CheckReply(amqp_rpc_reply_t reply, const char *op) -> void {
            if (reply.reply_type == AMQP_RESPONSE_NORMAL) {
                return;
            }
            if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION) {
                CheckStatus(reply.library_error, op);
            }
            spdlog::warn("{}: RabbitMQ server error (type={}, id={})",
                         op, static_cast<int>(reply.reply_type), reply.reply.id);
            throw Error(ErrorCode::Unavailable, op);
        }

        auto OpenConnection(
            const config::BrokerConfig &cfg,
            std::string_view queue,
            int heartbeat_sec
        ) -> AmqpConn {
            AmqpConn conn(amqp_new_connection(), amqp_destroy_connection);
            auto *socket = conn ? amqp_tcp_socket_new(conn.get()) : nullptr;
            if (!socket) {
                throw Error(ErrorCode::Unavailable, "Cannot allocate RabbitMQ connection");
            }

            auto *state = conn.get();
            CheckStatus(amqp_set_handshake_timeout(state, &OP_TIMEOUT), "RabbitMQ handshake timeout");
            CheckStatus(amqp_set_rpc_timeout(state, &OP_TIMEOUT), "RabbitMQ RPC timeout");
            CheckStatus(amqp_socket_open_noblock(socket, cfg.host.c_str(), cfg.port, &OP_TIMEOUT),
                        "Cannot connect to RabbitMQ");

            CheckReply(amqp_login(state, cfg.vhost.c_str(), AMQP_DEFAULT_MAX_CHANNELS, AMQP_DEFAULT_FRAME_SIZE,
                                  heartbeat_sec, AMQP_SASL_METHOD_PLAIN, cfg.username.c_str(), cfg.password.c_str()),
                       "Cannot log in to RabbitMQ");

            amqp_channel_open(state, CHANNEL);
            CheckReply(amqp_get_rpc_reply(state), "Cannot open RabbitMQ channel");

            amqp_table_t args = amqp_empty_table;
            amqp_table_entry_t quorum{ToBytes("x-queue-type"), {AMQP_FIELD_KIND_UTF8, {.bytes = ToBytes("quorum")}}};
            if (cfg.use_quorum_queues) {
                args = {1, &quorum};
            }
            amqp_queue_declare(state, CHANNEL, ToBytes(queue), false, true, false, false, args);
            CheckReply(amqp_get_rpc_reply(state), "Cannot declare RabbitMQ queue");
            return conn;
        }

        class RabbitProducer final : public IMessageProducer {
        public:
            RabbitProducer(const config::BrokerConfig &cfg, std::string queue)
                : queue_(std::move(queue)), conn_(OpenConnection(cfg, queue_, AMQP_DEFAULT_HEARTBEAT)) {
                amqp_confirm_select(conn_.get(), CHANNEL);
                CheckReply(amqp_get_rpc_reply(conn_.get()), "Cannot enable publisher confirms");
            }

            auto Publish(const BrokerMessage &message) -> void override {
                amqp_basic_properties_t props{};
                props._flags = AMQP_BASIC_DELIVERY_MODE_FLAG;
                props.delivery_mode = 2;
                if (!message.correlation_id.empty()) {
                    props._flags |= AMQP_BASIC_CORRELATION_ID_FLAG;
                    props.correlation_id = ToBytes(message.correlation_id);
                }

                auto *state = conn_.get();
                amqp_maybe_release_buffers(state);
                CheckStatus(amqp_basic_publish(state, CHANNEL, amqp_empty_bytes, ToBytes(queue_),
                                               false, false, &props, ToBytes(message.payload)),
                            "Cannot publish RabbitMQ message");

                amqp_publisher_confirm_t confirm{};
                CheckReply(amqp_publisher_confirm_wait(state, &OP_TIMEOUT, &confirm),
                           "RabbitMQ did not confirm publication");
                if (confirm.method != AMQP_BASIC_ACK_METHOD) {
                    throw Error(ErrorCode::Unavailable, "RabbitMQ rejected message");
                }
            }

        private:
            std::string queue_;
            AmqpConn conn_;
        };

        class RabbitConsumer final : public IMessageConsumer {
        public:
            RabbitConsumer(const config::BrokerConfig &cfg, std::string_view queue)
                : conn_(OpenConnection(cfg, queue, CONSUMER_HEARTBEAT_SEC)) {
                auto *state = conn_.get();
                amqp_basic_qos(state, CHANNEL, 0, 1, false);
                CheckReply(amqp_get_rpc_reply(state), "Cannot set RabbitMQ prefetch");
                amqp_basic_consume(state, CHANNEL, ToBytes(queue), amqp_empty_bytes,
                                   false, false, false, amqp_empty_table);
                CheckReply(amqp_get_rpc_reply(state), "Cannot subscribe to RabbitMQ queue");
            }

            auto Poll(std::chrono::milliseconds timeout) -> std::optional<BrokerDelivery> override {
                const timeval wait{
                    static_cast<long>(timeout.count() / 1000),
                    static_cast<long>((timeout.count() % 1000) * 1000)
                };
                auto *state = conn_.get();
                amqp_maybe_release_buffers(state);

                amqp_envelope_t raw{};
                const auto reply = amqp_consume_message(state, &raw, &wait, 0);
                if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION &&
                    reply.library_error == AMQP_STATUS_TIMEOUT) {
                    return std::nullopt;
                }
                CheckReply(reply, "Cannot read RabbitMQ delivery");

                const AmqpEnvelope envelope(&raw, amqp_destroy_envelope);
                if (raw.message.body.len > MAX_BODY_BYTES) {
                    Reject(raw.delivery_tag, false);
                    return std::nullopt;
                }

                std::string corr_id;
                if (raw.message.properties._flags & AMQP_BASIC_CORRELATION_ID_FLAG) {
                    corr_id = FromBytes(raw.message.properties.correlation_id);
                }
                return BrokerDelivery{
                    raw.delivery_tag,
                    BrokerMessage{FromBytes(raw.message.body), std::move(corr_id)}
                };
            }

            auto Ack(std::uint64_t tag) -> void override {
                CheckStatus(amqp_basic_ack(conn_.get(), CHANNEL, tag, false), "Cannot ack RabbitMQ message");
            }

            auto Reject(std::uint64_t tag) -> void override {
                CheckStatus(amqp_basic_reject(conn_.get(), CHANNEL, tag, requeue ? 1 : 0),
                            "Cannot reject RabbitMQ message");
            }

        private:
            AmqpConn conn_;
        };

    } // namespace

    RabbitBroker::RabbitBroker(config::BrokerConfig config)
        : config_(std::move(config)) {}

    auto RabbitBroker::OpenProducer(std::string_view queue) -> std::unique_ptr<IMessageProducer> {
        return std::make_unique<RabbitProducer>(config_, std::string(queue));
    }

    auto RabbitBroker::OpenConsumer(std::string_view queue) -> std::unique_ptr<IMessageConsumer> {
        return std::make_unique<RabbitConsumer>(config_, queue);
    }

} // namespace krypton::server::events

// #ifdef _WIN32
// #include <winsock2.h>
// #else
// #include <sys/time.h>
// #endif
//
// #include <krypton/events/message_broker.h>
// #include <krypton/server/error.h>
//
// #include <rabbitmq-c/amqp.h>
// #include <rabbitmq-c/tcp_socket.h>
// #include <spdlog/spdlog.h>
//
// #include <iterator>
// #include <string_view>
// #include <type_traits>
// #include <utility>
//
// namespace krypton::server::events {
//     namespace {
//
//         constexpr amqp_channel_t CHANNEL = 1;
//         constexpr timeval OP_TIMEOUT{8, 0};
//         constexpr int HEARTBEAT_SEC = 30;
//         constexpr std::size_t MAX_BODY_BYTES = 2 * 1024 * 1024;
//
//         using AmqpConn = std::unique_ptr<
//             std::remove_pointer_t<amqp_connection_state_t>,
//             decltype(&amqp_destroy_connection)
//         >;
//         using AmqpEnvelope = std::unique_ptr<
//             amqp_envelope_t,
//             decltype(&amqp_destroy_envelope)
//         >;
//
//         auto ToBytes(std::string_view sv) noexcept -> amqp_bytes_t {
//             return {sv.size(), const_cast<char *>(sv.data())};
//         }
//
//         auto FromBytes(amqp_bytes_t b) -> std::string {
//             return b.len ? std::string(static_cast<const char *>(b.bytes), b.len) : std::string{};
//         }
//
//         auto ToTimeval(std::chrono::milliseconds ms) noexcept -> timeval {
//             return {
//                 static_cast<long>(ms.count() / 1000),
//                 static_cast<long>((ms.count() % 1000) * 1000)
//             };
//         }
//
//         auto CheckStatus(int status, const char *op) -> void {
//             if (status != AMQP_STATUS_OK) {
//                 spdlog::warn("{}: {}", op, amqp_error_string2(status));
//                 throw Error(ErrorCode::Unavailable, op);
//             }
//         }
//
//         auto CheckReply(amqp_rpc_reply_t reply, const char *op) -> void {
//             if (reply.reply_type == AMQP_RESPONSE_NORMAL) {
//                 return;
//             }
//             if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION) {
//                 CheckStatus(reply.library_error, op);
//             }
//             if (reply.reply_type == AMQP_RESPONSE_SERVER_EXCEPTION) {
//                 amqp_bytes_t text{};
//                 if (reply.reply.id == AMQP_CHANNEL_CLOSE_METHOD) {
//                     text = static_cast<const amqp_channel_close_t *>(reply.reply.decoded)->reply_text;
//                 } else if (reply.reply.id == AMQP_CONNECTION_CLOSE_METHOD) {
//                     text = static_cast<const amqp_connection_close_t *>(reply.reply.decoded)->reply_text;
//                 }
//                 if (text.len != 0) {
//                     spdlog::warn("{}: {}", op, std::string_view(static_cast<const char *>(text.bytes), text.len));
//                 }
//             }
//             throw Error(ErrorCode::Unavailable, op);
//         }
//
//         auto ConnectRabbit(const config::BrokerConfig &cfg) -> AmqpConn {
//             AmqpConn conn(amqp_new_connection(), amqp_destroy_connection);
//             auto *socket = conn ? amqp_tcp_socket_new(conn.get()) : nullptr;
//             if (!socket) {
//                 throw Error(ErrorCode::Unavailable, "Cannot allocate RabbitMQ connection");
//             }
//
//             auto *state = conn.get();
//             CheckStatus(amqp_set_handshake_timeout(state, &OP_TIMEOUT), "RabbitMQ handshake timeout");
//             CheckStatus(amqp_set_rpc_timeout(state, &OP_TIMEOUT), "RabbitMQ RPC timeout");
//             CheckStatus(amqp_socket_open_noblock(socket, cfg.host.c_str(), cfg.port, &OP_TIMEOUT),
//                         "Cannot connect to RabbitMQ");
//
//             CheckReply(amqp_login(state, cfg.vhost.c_str(), AMQP_DEFAULT_MAX_CHANNELS, AMQP_DEFAULT_FRAME_SIZE,
//                                   HEARTBEAT_SEC, AMQP_SASL_METHOD_PLAIN, cfg.username.c_str(), cfg.password.c_str()),
//                        "Cannot log in to RabbitMQ");
//
//             amqp_channel_open(state, CHANNEL);
//             CheckReply(amqp_get_rpc_reply(state), "Cannot open RabbitMQ channel");
//             return conn;
//         }
//
//         auto DeclareQueue(
//             amqp_connection_state_t state,
//             std::string_view queue,
//             const config::BrokerConfig &cfg
//         ) -> void {
//             const char *type = cfg.use_quorum_queues ? "quorum" : "classic";
//             amqp_table_entry_t args[]{
//                 {ToBytes("x-queue-type"),              {AMQP_FIELD_KIND_UTF8,    {.bytes = ToBytes(type)}}},
//                 {ToBytes("x-message-ttl"),             {AMQP_FIELD_KIND_I32,     {.i32 = static_cast<std::int32_t>(cfg.message_ttl_ms)}}},
//                 {ToBytes("x-max-length-bytes"),        {AMQP_FIELD_KIND_I32,     {.i32 = static_cast<std::int32_t>(cfg.queue_max_bytes)}}},
//                 {ToBytes("x-overflow"),                {AMQP_FIELD_KIND_UTF8,    {.bytes = ToBytes("reject-publish")}}},
//                 {ToBytes("x-single-active-consumer"),  {AMQP_FIELD_KIND_BOOLEAN, {.boolean = true}}}
//             };
//             amqp_queue_declare(state, CHANNEL, ToBytes(queue), false, true, false, false,
//                                {static_cast<int>(std::size(args)), args});
//             CheckReply(amqp_get_rpc_reply(state), "Cannot declare RabbitMQ queue");
//         }
//
//         auto OpenQueueConnection(const config::BrokerConfig &cfg, std::string_view queue) -> AmqpConn {
//             auto conn = ConnectRabbit(cfg);
//             DeclareQueue(conn.get(), queue, cfg);
//             return conn;
//         }
//
//         class RabbitProducer final : public IMessageProducer {
//         public:
//             RabbitProducer(config::BrokerConfig cfg, std::string queue)
//                 : config_(std::move(cfg)), queue_(std::move(queue)), conn_(Connect()) {}
//
//             auto Publish(const BrokerMessage &message) -> void override {
//                 EnsureAlive();
//
//                 amqp_basic_properties_t props{};
//                 props._flags = AMQP_BASIC_DELIVERY_MODE_FLAG;
//                 props.delivery_mode = 2; // persistent
//                 if (!message.correlation_id.empty()) {
//                     props._flags |= AMQP_BASIC_CORRELATION_ID_FLAG;
//                     props.correlation_id = ToBytes(message.correlation_id);
//                 }
//
//                 auto *state = conn_.get();
//                 amqp_maybe_release_buffers(state);
//                 try {
//                     CheckStatus(amqp_basic_publish(state, CHANNEL, amqp_empty_bytes, ToBytes(queue_),
//                                                    true, false, &props, ToBytes(message.payload)),
//                                 "Cannot publish RabbitMQ message");
//
//                     amqp_publisher_confirm_t confirm{};
//                     CheckReply(amqp_publisher_confirm_wait(state, &OP_TIMEOUT, &confirm),
//                                "RabbitMQ did not confirm publication");
//                     if (confirm.method != AMQP_BASIC_ACK_METHOD) {
//                         throw Error(ErrorCode::Unavailable, "RabbitMQ rejected message");
//                     }
//                     last_activity_ = std::chrono::steady_clock::now();
//                 } catch (...) {
//                     conn_.reset();
//                     throw;
//                 }
//             }
//
//         private:
//             auto Connect() const -> AmqpConn {
//                 auto conn = OpenQueueConnection(config_, queue_);
//                 amqp_confirm_select(conn.get(), CHANNEL);
//                 CheckReply(amqp_get_rpc_reply(conn.get()), "Cannot enable publisher confirms");
//                 return conn;
//             }
//
//             auto EnsureAlive() -> void {
//                 if (!conn_) {
//                     throw Error(ErrorCode::Unavailable, "RabbitMQ producer disconnected");
//                 }
//                 const auto hb = std::chrono::seconds(amqp_get_heartbeat(conn_.get()));
//                 if (hb.count() > 0 && std::chrono::steady_clock::now() - last_activity_ >= hb) {
//                     conn_ = Connect();
//                 }
//             }
//
//             config::BrokerConfig config_;
//             std::string queue_;
//             AmqpConn conn_;
//             std::chrono::steady_clock::time_point last_activity_ = std::chrono::steady_clock::now();
//         };
//
//         class RabbitConsumer final : public IMessageConsumer {
//         public:
//             RabbitConsumer(const config::BrokerConfig &cfg, std::string_view queue)
//                 : conn_(OpenQueueConnection(cfg, queue)) {
//                 auto *state = conn_.get();
//                 amqp_basic_qos(state, CHANNEL, 0, 1, false);
//                 CheckReply(amqp_get_rpc_reply(state), "Cannot set RabbitMQ prefetch");
//                 amqp_basic_consume(state, CHANNEL, ToBytes(queue), amqp_empty_bytes,
//                                    false, false, false, amqp_empty_table);
//                 CheckReply(amqp_get_rpc_reply(state), "Cannot subscribe to RabbitMQ queue");
//             }
//
//             auto Poll(std::chrono::milliseconds timeout) -> std::optional<BrokerDelivery> override {
//                 const timeval wait = ToTimeval(timeout);
//                 auto *state = conn_.get();
//                 amqp_maybe_release_buffers(state);
//
//                 amqp_envelope_t raw{};
//                 const auto reply = amqp_consume_message(state, &raw, &wait, 0);
//                 if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION &&
//                     reply.library_error == AMQP_STATUS_TIMEOUT) {
//                     return std::nullopt;
//                 }
//                 CheckReply(reply, "Cannot read RabbitMQ delivery");
//
//                 const AmqpEnvelope envelope(&raw, amqp_destroy_envelope);
//                 if (raw.message.body.len > MAX_BODY_BYTES) {
//                     spdlog::warn("Dropping oversized RabbitMQ message ({} bytes)", raw.message.body.len);
//                     Reject(raw.delivery_tag);
//                     return std::nullopt;
//                 }
//
//                 std::string corr_id;
//                 if (raw.message.properties._flags & AMQP_BASIC_CORRELATION_ID_FLAG) {
//                     corr_id = FromBytes(raw.message.properties.correlation_id);
//                 }
//
//                 return BrokerDelivery{
//                     raw.delivery_tag,
//                     BrokerMessage{FromBytes(raw.message.body), std::move(corr_id)}
//                 };
//             }
//
//             auto Ack(std::uint64_t tag) -> void override {
//                 CheckStatus(amqp_basic_ack(conn_.get(), CHANNEL, tag, false), "Cannot acknowledge RabbitMQ message");
//             }
//
//             auto Reject(std::uint64_t tag) -> void override {
//                 CheckStatus(amqp_basic_reject(conn_.get(), CHANNEL, tag, false),
//                             "Cannot reject RabbitMQ message");
//             }
//
//         private:
//             AmqpConn conn_;
//         };
//
//     } // namespace
//
//     RabbitBroker::RabbitBroker(config::BrokerConfig config)
//         : config_(std::move(config)) {}
//
//     auto RabbitBroker::OpenProducer(std::string_view queue) -> std::unique_ptr<IMessageProducer> {
//         return std::make_unique<RabbitProducer>(config_, std::string(queue));
//     }
//
//     auto RabbitBroker::OpenConsumer(std::string_view queue) -> std::unique_ptr<IMessageConsumer> {
//         return std::make_unique<RabbitConsumer>(config_, queue);
//     }
//
// } // namespace krypton::server::events
