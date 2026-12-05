#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/time.h>
#endif

#include <krypton/events/broker.h>
#include <krypton/server/error.h>
#include <krypton/wire/cipher_fragment.h>

#include <rabbitmq-c/amqp.h>
#include <rabbitmq-c/tcp_socket.h>
#include <spdlog/spdlog.h>

#include <iterator>
#include <string_view>
#include <type_traits>
#include <utility>


namespace krypton::server::events {
    namespace {
        constexpr amqp_channel_t CHANNEL = 1;
        constexpr timeval OPERATION_TIMEOUT{8, 0};
        constexpr int HEARTBEAT_SECONDS = 30;
        constexpr std::size_t MAX_MESSAGE_BYTES = 2 * 1024 * 1024;

        using Connection = std::unique_ptr<
            std::remove_pointer_t<amqp_connection_state_t>, decltype(&amqp_destroy_connection)
        >;

        auto CheckStatus(
            int status,
            const char *operation
        ) -> void {
            if (status != AMQP_STATUS_OK) {
                spdlog::warn("{}: {}", operation, amqp_error_string2(status));
                throw Error(ErrorCode::Unavailable, operation);
            }
        }

        auto CheckReply(
            amqp_rpc_reply_t reply,
            const char *operation
        ) -> void {
            if (reply.reply_type == AMQP_RESPONSE_NORMAL) {
                return;
            }
            if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION) {
                CheckStatus(reply.library_error, operation);
            }
            if (reply.reply_type == AMQP_RESPONSE_SERVER_EXCEPTION) {
                amqp_bytes_t text{};
                if (reply.reply.id == AMQP_CHANNEL_CLOSE_METHOD) {
                    text = static_cast<const amqp_channel_close_t *>(reply.reply.decoded)->reply_text;
                } else if (reply.reply.id == AMQP_CONNECTION_CLOSE_METHOD) {
                    text = static_cast<const amqp_connection_close_t *>(reply.reply.decoded)->reply_text;
                }
                if (text.len != 0) {
                    spdlog::warn("{}: {}", operation, std::string_view(static_cast<const char *>(text.bytes), text.len));
                }
            }
            throw Error(ErrorCode::Unavailable, operation);
        }

        auto OpenConnection(
            const config::BrokerConfig &config,
            const std::string &queue
        ) -> Connection {
            Connection connection(amqp_new_connection(), amqp_destroy_connection);
            if (!connection) {
                throw Error(ErrorCode::Unavailable, "Cannot allocate RabbitMQ connection");
            }
            const auto state = connection.get();
            auto *socket = amqp_tcp_socket_new(state);
            if (!socket) {
                throw Error(ErrorCode::Unavailable, "Cannot allocate RabbitMQ socket");
            }

            CheckStatus(amqp_set_handshake_timeout(state, &OPERATION_TIMEOUT), "Cannot set RabbitMQ handshake timeout");
            CheckStatus(amqp_set_rpc_timeout(state, &OPERATION_TIMEOUT), "Cannot set RabbitMQ RPC timeout");
            CheckStatus(amqp_socket_open_noblock(socket, config.host.c_str(), config.port, &OPERATION_TIMEOUT),
                        "Cannot connect to RabbitMQ");
            CheckReply(amqp_login(state, config.vhost.c_str(), CHANNEL, AMQP_DEFAULT_FRAME_SIZE, HEARTBEAT_SECONDS,
                                  AMQP_SASL_METHOD_PLAIN, config.username.c_str(), config.password.c_str()),
                       "Cannot log in to RabbitMQ");
            amqp_channel_open(state, CHANNEL);
            CheckReply(amqp_get_rpc_reply(state), "Cannot open RabbitMQ channel");

            amqp_table_entry_t arguments[]{
                {amqp_cstring_bytes("x-queue-type"),
                 {AMQP_FIELD_KIND_UTF8, {.bytes = amqp_cstring_bytes(config.use_quorum_queues ? "quorum" : "classic")}}},
                {amqp_cstring_bytes("x-message-ttl"),
                 {AMQP_FIELD_KIND_I32, {.i32 = static_cast<std::int32_t>(config.message_ttl_ms)}}},
                {amqp_cstring_bytes("x-max-length-bytes"),
                 {AMQP_FIELD_KIND_I32, {.i32 = static_cast<std::int32_t>(config.queue_max_bytes)}}},
                {amqp_cstring_bytes("x-overflow"), {AMQP_FIELD_KIND_UTF8, {.bytes = amqp_cstring_bytes("reject-publish")}}},
                {amqp_cstring_bytes("x-single-active-consumer"), {AMQP_FIELD_KIND_BOOLEAN, {.boolean = true}}}
            };
            amqp_queue_declare(state, CHANNEL, amqp_cstring_bytes(queue.c_str()), false, true, false, false,
                               {static_cast<int>(std::size(arguments)), arguments});
            CheckReply(amqp_get_rpc_reply(state), "Cannot declare RabbitMQ queue");
            return connection;
        }

        class Publisher final : public IPublisher {
        public:
            Publisher(
                const config::BrokerConfig &config,
                std::string queue
            ) : config_(config), queue_(std::move(queue)), connection_(Connect()) {}

        public:
            auto Publish(
                const CipherFragment &fragment,
                const std::string &connection_id
            ) -> void override {
                if (!connection_) {
                    throw Error(ErrorCode::Unavailable, "RabbitMQ publisher disconnected");
                }
                const auto heartbeat = std::chrono::seconds(amqp_get_heartbeat(connection_.get()));
                if (heartbeat.count() > 0 && std::chrono::steady_clock::now() - last_activity_ >= heartbeat) {
                    connection_ = Connect();
                }

                api::v1::CipherFragment wire;
                WriteFragment(fragment, wire);
                auto body = wire.SerializeAsString();
                amqp_basic_properties_t properties{};
                properties._flags = AMQP_BASIC_DELIVERY_MODE_FLAG | AMQP_BASIC_CORRELATION_ID_FLAG;
                properties.delivery_mode = 2;
                properties.correlation_id = amqp_cstring_bytes(connection_id.c_str());

                const auto state = connection_.get();
                amqp_maybe_release_buffers(state);
                try {
                    CheckStatus(amqp_basic_publish(state, CHANNEL, amqp_empty_bytes, amqp_cstring_bytes(queue_.c_str()),
                                                   true, false, &properties, {body.size(), body.data()}),
                                "Cannot publish RabbitMQ fragment");

                    amqp_publisher_confirm_t confirm{};
                    CheckReply(amqp_publisher_confirm_wait(state, &OPERATION_TIMEOUT, &confirm),
                               "RabbitMQ did not confirm publication");
                    if (confirm.method != AMQP_BASIC_ACK_METHOD) {
                        throw Error(ErrorCode::Unavailable, "RabbitMQ rejected a cipher fragment");
                    }
                    last_activity_ = std::chrono::steady_clock::now();
                } catch (...) {
                    connection_.reset();
                    throw;
                }
            }

        private:
            auto Connect() const -> Connection {
                auto connection = OpenConnection(config_, queue_);
                amqp_confirm_select(connection.get(), CHANNEL);
                CheckReply(amqp_get_rpc_reply(connection.get()), "Cannot enable RabbitMQ publisher confirms");
                return connection;
            }

            config::BrokerConfig config_;
            std::string queue_;
            Connection connection_;
            std::chrono::steady_clock::time_point last_activity_ = std::chrono::steady_clock::now();
        };

        class Consumer final : public IConsumer {
        public:
            Consumer(
                const config::BrokerConfig &config,
                const std::string &queue
            ) : connection_(OpenConnection(config, queue)) {
                const auto state = connection_.get();
                amqp_basic_qos(state, CHANNEL, 0, 1, false);
                CheckReply(amqp_get_rpc_reply(state), "Cannot set RabbitMQ prefetch");
                amqp_basic_consume(state, CHANNEL, amqp_cstring_bytes(queue.c_str()), amqp_empty_bytes,
                                   false, false, false, amqp_empty_table);
                CheckReply(amqp_get_rpc_reply(state), "Cannot subscribe to RabbitMQ queue");
            }

        public:
            auto Next(
                std::chrono::milliseconds timeout
            ) -> std::optional<Delivery> override {
                const timeval wait{static_cast<long>(timeout.count() / 1000),
                                   static_cast<long>(timeout.count() % 1000 * 1000)};
                const auto state = connection_.get();
                amqp_maybe_release_buffers(state);

                amqp_envelope_t envelope{};
                const auto reply = amqp_consume_message(state, &envelope, &wait, 0);
                if (reply.reply_type == AMQP_RESPONSE_LIBRARY_EXCEPTION && reply.library_error == AMQP_STATUS_TIMEOUT) {
                    return std::nullopt;
                }
                CheckReply(reply, "Cannot read RabbitMQ delivery");
                const std::unique_ptr<amqp_envelope_t, decltype(&amqp_destroy_envelope)> message(
                    &envelope, amqp_destroy_envelope
                );
                const auto &body = envelope.message.body;
                const auto &properties = envelope.message.properties;
                api::v1::CipherFragment wire;
                if (!(properties._flags & AMQP_BASIC_CORRELATION_ID_FLAG) ||
                    properties.correlation_id.len == 0 || body.len > MAX_MESSAGE_BYTES ||
                    !wire.ParseFromArray(body.bytes, static_cast<int>(body.len)) ||
                    !api::v1::TransferState_IsValid(wire.state())) {
                    spdlog::warn("Dropping malformed RabbitMQ cipher fragment");
                    CheckStatus(amqp_basic_reject(state, CHANNEL, envelope.delivery_tag, false),
                                "Cannot discard malformed RabbitMQ fragment");
                    return std::nullopt;
                }
                const auto &id = properties.correlation_id;
                return Delivery{
                    envelope.delivery_tag, std::string(static_cast<const char *>(id.bytes), id.len), ReadFragment(wire)
                };
            }

            auto Acknowledge(
                std::uint64_t tag
            ) -> void override {
                CheckStatus(amqp_basic_ack(connection_.get(), CHANNEL, tag, false), "Cannot acknowledge RabbitMQ fragment");
            }

        private:
            Connection connection_;
        };
    } // namespace

    RabbitBroker::RabbitBroker(
        config::BrokerConfig config
    ) : config_(std::move(config)) {}

    auto RabbitBroker::OpenPublisher(
        const std::string &recipient_id
    ) -> std::unique_ptr<IPublisher> {
        return std::make_unique<Publisher>(config_, "krypton.cipher." + recipient_id);
    }

    auto RabbitBroker::OpenConsumer(
        const std::string &recipient_id
    ) -> std::unique_ptr<IConsumer> {
        return std::make_unique<Consumer>(config_, "krypton.cipher." + recipient_id);
    }

} // namespace krypton::server::events
