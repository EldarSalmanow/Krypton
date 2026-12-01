#include <boost/asio.hpp>

#include <krypton/broker/broker.h>
#include <krypton/rpc/cipher_fragment.h>

#include <amqpcpp.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <thread>
#include <utility>


namespace krypton::server::broker {
    namespace {
        namespace asio = boost::asio;
        using asio::ip::tcp;
        using namespace std::chrono_literals;
        using domain::Error;
        using domain::ErrorCode;

        constexpr auto OPERATION_TIMEOUT = 8s;

        // AMQP state and the socket are confined to the io_context thread.
        class RabbitSession final : private AMQP::ConnectionHandler, public std::enable_shared_from_this<RabbitSession> {
        public:
            RabbitSession(asio::io_context &io, config::BrokerConfig config, const std::string &recipient)
                : socket_(io), resolver_(io), heartbeat_(io), config_(std::move(config)),
                  queue_("krypton.cipher." + recipient) {}

            auto Open(bool consumer) -> void {
                Execute([consumer](RabbitSession &self) { self.Connect(consumer); });
            }

            auto Close() -> void {
                asio::post(socket_.get_executor(), [self = shared_from_this()] {
                    self->Fail(nullptr);
                });
            }

            auto Publish(const domain::CipherFragment &fragment, const std::string &connection_id) -> void {
                api::v1::CipherFragment wire;
                rpc::WriteFragment(fragment, wire);
                auto body = wire.SerializeAsString();
                Execute([body = std::move(body), connection_id](RabbitSession &self) {
                    AMQP::Envelope envelope(body.data(), body.size());
                    envelope.setDeliveryMode(2);
                    envelope.setContentType("application/x-protobuf");
                    envelope.setCorrelationID(connection_id);
                    self.returned_ = false;
                    if (!self.channel_->publish("", self.queue_, envelope, AMQP::mandatory)) {
                        self.Fail("Cannot publish cipher fragment");
                    }
                });
            }

            auto Next(std::chrono::milliseconds timeout) -> std::optional<Delivery> {
                std::unique_lock lock(inbox_mutex_);
                inbox_changed_.wait_for(lock, timeout, [this] { return delivery_ || disconnected_; });
                if (disconnected_) {
                    throw Error(ErrorCode::Unavailable, "RabbitMQ consumer disconnected");
                }
                return std::exchange(delivery_, std::nullopt);
            }

            auto Acknowledge(std::uint64_t tag) -> void {
                Execute([tag](RabbitSession &self) {
                    if (!self.channel_->ack(tag)) {
                        self.Fail("Cannot acknowledge cipher fragment");
                        return;
                    }
                    self.flush_pending_ = true;
                    self.FinishFlush();
                });
            }

        private:
            template<typename Operation>
            auto Execute(Operation operation) -> void {
                auto promise = std::make_shared<std::promise<void>>();
                auto result = promise->get_future();
                asio::post(socket_.get_executor(), [
                    self = shared_from_this(), promise, operation = std::move(operation)
                ]() mutable {
                    if (self->failed_) {
                        promise->set_exception(std::make_exception_ptr(Error(ErrorCode::Unavailable, "RabbitMQ disconnected")));
                        return;
                    }
                    self->pending_ = std::move(promise);
                    try {
                        operation(*self);
                    } catch (const std::exception &error) {
                        self->Fail(error.what());
                    }
                });
                if (result.wait_for(OPERATION_TIMEOUT) == std::future_status::timeout) {
                    Close();
                    throw Error(ErrorCode::Unavailable, "RabbitMQ operation timed out");
                }
                result.get();
            }

            auto Complete() -> void {
                if (pending_) {
                    std::exchange(pending_, {})->set_value();
                }
            }

            auto FinishFlush() -> void {
                if (flush_pending_ && output_.empty()) {
                    flush_pending_ = false;
                    Complete();
                }
            }

            auto Fail(const char *reason) -> void {
                if (std::exchange(failed_, true)) {
                    return;
                }
                if (reason) {
                    spdlog::warn("RabbitMQ connection closed: {}", reason);
                }
                resolver_.cancel();
                heartbeat_.cancel();
                boost::system::error_code error;
                socket_.close(error);
                if (pending_) {
                    std::exchange(pending_, {})->set_exception(
                        std::make_exception_ptr(Error(ErrorCode::Unavailable, "RabbitMQ operation failed"))
                    );
                }
                {
                    const std::lock_guard lock(inbox_mutex_);
                    disconnected_ = true;
                    delivery_.reset();
                }
                inbox_changed_.notify_all();
            }

            auto Connect(bool consumer) -> void {
                consume_ = consumer;
                resolver_.async_resolve(config_.host, std::to_string(config_.port), [
                    self = shared_from_this()
                ](const boost::system::error_code &error, const tcp::resolver::results_type &addresses) {
                    if (error) {
                        self->Fail(error.message().c_str());
                        return;
                    }
                    if (self->failed_) {
                        return;
                    }
                    asio::async_connect(self->socket_, addresses, [
                        self
                    ](const boost::system::error_code &connect_error, const tcp::endpoint &) {
                        if (connect_error) {
                            self->Fail(connect_error.message().c_str());
                        } else if (!self->failed_) {
                            self->connection_ = std::make_unique<AMQP::Connection>(
                                static_cast<AMQP::ConnectionHandler *>(self.get()),
                                AMQP::Login(self->config_.username, self->config_.password), self->config_.vhost
                            );
                            self->Read();
                        }
                    });
                });
            }

            auto onReady(AMQP::Connection *connection) -> void override {
                channel_ = std::make_unique<AMQP::Channel>(connection);
                const auto on_error = [this](const char *reason) { Fail(reason); };
                channel_->onError(on_error);

                AMQP::Table arguments;
                arguments.set("x-queue-type", config_.use_quorum_queues ? "quorum" : "classic");
                arguments.set("x-message-ttl", static_cast<std::int32_t>(config_.message_ttl_ms));
                arguments.set("x-max-length-bytes", static_cast<std::int32_t>(config_.queue_max_bytes));
                arguments.set("x-overflow", "reject-publish");
                arguments.set("x-single-active-consumer", true);
                channel_->declareQueue(queue_, AMQP::durable, arguments).onError(on_error);

                if (consume_) {
                    channel_->setQos(1).onError(on_error);
                    channel_->consume(queue_)
                        .onSuccess([this](const std::string &) { Complete(); })
                        .onReceived([this](const AMQP::Message &message, std::uint64_t tag, bool) { Receive(message, tag); })
                        .onCancelled([this](const std::string &) { Fail("Consumer cancelled by RabbitMQ"); })
                        .onError(on_error);
                } else {
                    channel_->recall().onReturned([this](const AMQP::Message &, std::int16_t, const std::string &) {
                        returned_ = true;
                    });
                    channel_->confirmSelect()
                        .onSuccess([this] { Complete(); })
                        .onAck([this](std::uint64_t, bool) {
                            if (returned_) {
                                Fail("Cipher fragment was unroutable");
                            } else {
                                Complete();
                            }
                        })
                        .onNack([this](std::uint64_t, bool, bool) { Fail("RabbitMQ rejected a cipher fragment"); })
                        .onError(on_error);
                }
            }

            auto Receive(const AMQP::Message &message, std::uint64_t tag) -> void {
                if (failed_) {
                    return;
                }
                api::v1::CipherFragment wire;
                if (message.bodySize() > 2 * 1024 * 1024 || message.correlationID().empty() ||
                    !wire.ParseFromArray(message.body(), static_cast<int>(message.bodySize())) ||
                    !api::v1::TransferState_IsValid(wire.state())) {
                    spdlog::warn("Dropping malformed RabbitMQ cipher fragment");
                    if (!channel_->reject(tag)) {
                        Fail("Cannot discard malformed cipher fragment");
                    }
                    return;
                }
                {
                    const std::lock_guard lock(inbox_mutex_);
                    delivery_ = Delivery{tag, message.correlationID(), rpc::ReadFragment(wire)};
                }
                inbox_changed_.notify_one();
            }

            auto onNegotiate(AMQP::Connection *, std::uint16_t interval) -> std::uint16_t override {
                const auto seconds = interval == 0 ? 30u : std::min<unsigned>(interval, 30);
                heartbeat_interval_ = std::chrono::seconds(seconds);
                ScheduleHeartbeat();
                return static_cast<std::uint16_t>(seconds);
            }

            auto ScheduleHeartbeat() -> void {
                heartbeat_.expires_after(heartbeat_interval_ / 2);
                heartbeat_.async_wait([self = shared_from_this()](const boost::system::error_code &error) {
                    if (error || self->failed_) {
                        return;
                    }
                    if (std::chrono::steady_clock::now() - self->last_read_ > self->heartbeat_interval_ * 2) {
                        self->Fail("RabbitMQ heartbeat timed out");
                        return;
                    }
                    self->connection_->heartbeat();
                    self->ScheduleHeartbeat();
                });
            }

            auto onError(AMQP::Connection *, const char *message) -> void override {
                Fail(message);
            }

            auto onClosed(AMQP::Connection *) -> void override {
                Fail("RabbitMQ closed the connection");
            }

            auto Read() -> void {
                socket_.async_read_some(asio::buffer(read_buffer_), [
                    self = shared_from_this()
                ](const boost::system::error_code &error, std::size_t size) {
                    if (error) {
                        self->Fail(error.message().c_str());
                        return;
                    }
                    if (self->failed_) {
                        return;
                    }
                    self->last_read_ = std::chrono::steady_clock::now();
                    self->input_.append(self->read_buffer_.data(), size);
                    const auto consumed = self->connection_->parse(self->input_.data(), self->input_.size());
                    self->input_.erase(0, static_cast<std::size_t>(consumed));
                    if (self->input_.size() > 1024 * 1024) {
                        self->Fail("RabbitMQ frame exceeds input buffer limit");
                    } else if (!self->failed_) {
                        self->Read();
                    }
                });
            }

            auto onData(AMQP::Connection *, const char *data, std::size_t size) -> void override {
                if (failed_) {
                    return;
                }
                output_.emplace_back(data, size);
                if (output_.size() == 1) {
                    Write();
                }
            }

            auto Write() -> void {
                asio::async_write(socket_, asio::buffer(output_.front()), [
                    self = shared_from_this()
                ](const boost::system::error_code &error, std::size_t) {
                    if (error) {
                        self->Fail(error.message().c_str());
                        return;
                    }
                    self->output_.pop_front();
                    self->FinishFlush();
                    if (!self->failed_ && !self->output_.empty()) {
                        self->Write();
                    }
                });
            }

            tcp::socket socket_;
            tcp::resolver resolver_;
            asio::steady_timer heartbeat_;
            config::BrokerConfig config_;
            std::string queue_;
            std::array<char, 16 * 1024> read_buffer_{};
            std::string input_;
            std::deque<std::string> output_;
            std::chrono::steady_clock::time_point last_read_ = std::chrono::steady_clock::now();
            std::chrono::steady_clock::duration heartbeat_interval_{};
            bool failed_ = false;
            bool consume_ = false;
            bool returned_ = false;
            bool flush_pending_ = false;
            std::shared_ptr<std::promise<void>> pending_;
            std::mutex inbox_mutex_;
            std::condition_variable inbox_changed_;
            std::optional<Delivery> delivery_;
            bool disconnected_ = false;
            std::unique_ptr<AMQP::Connection> connection_;
            std::unique_ptr<AMQP::Channel> channel_;
        };

        class Publisher final : public IPublisher {
        public:
            explicit Publisher(std::shared_ptr<RabbitSession> session) : session_(std::move(session)) {}
            ~Publisher() override { session_->Close(); }

            auto Publish(const domain::CipherFragment &fragment, const std::string &connection_id) -> void override {
                session_->Publish(fragment, connection_id);
            }

        private:
            std::shared_ptr<RabbitSession> session_;
        };

        class Consumer final : public IConsumer {
        public:
            explicit Consumer(std::shared_ptr<RabbitSession> session) : session_(std::move(session)) {}
            ~Consumer() override { session_->Close(); }

            auto Next(std::chrono::milliseconds timeout) -> std::optional<Delivery> override {
                return session_->Next(timeout);
            }

            auto Acknowledge(std::uint64_t tag) -> void override {
                session_->Acknowledge(tag);
            }

        private:
            std::shared_ptr<RabbitSession> session_;
        };
    } // namespace

    class RabbitBroker::Runtime {
    public:
        explicit Runtime(config::BrokerConfig config)
            : config_(std::move(config)), worker_([this] { io_.run(); }) {}

        ~Runtime() {
            work_.reset();
            worker_.join();
        }

        auto Open(const std::string &recipient, bool consumer) -> std::shared_ptr<RabbitSession> {
            auto session = std::make_shared<RabbitSession>(io_, config_, recipient);
            session->Open(consumer);
            return session;
        }

    private:
        config::BrokerConfig config_;
        asio::io_context io_;
        asio::executor_work_guard<asio::io_context::executor_type> work_ = asio::make_work_guard(io_);
        std::thread worker_;
    };

    RabbitBroker::RabbitBroker(config::BrokerConfig config) : runtime_(std::make_unique<Runtime>(std::move(config))) {}

    RabbitBroker::~RabbitBroker() = default;

    auto RabbitBroker::OpenPublisher(const std::string &recipient_id) -> std::unique_ptr<IPublisher> {
        return std::make_unique<Publisher>(runtime_->Open(recipient_id, false));
    }

    auto RabbitBroker::OpenConsumer(const std::string &recipient_id) -> std::unique_ptr<IConsumer> {
        return std::make_unique<Consumer>(runtime_->Open(recipient_id, true));
    }

} // namespace krypton::server::broker
