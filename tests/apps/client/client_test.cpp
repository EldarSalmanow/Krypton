#include <krypton/client/client.h>
#include <krypton/client/files.h>
#include <krypton/client/session.h>

#include <krypton/api/cipher.h>
#include <krypton/api/protocol.h>

#include <grpcpp/grpcpp.h>
#include <gtest/gtest.h>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <deque>
#include <mutex>


namespace krypton::client {

    namespace {

        using namespace std::chrono_literals;
        using google::protobuf::Empty;
        using grpc::ServerContext;
        using grpc::Status;

        constexpr auto kChat = "35a1f8a2-7015-48ca-a819-4e07be35f035";
        constexpr auto kId = "d6b07d45-717c-4562-a301-45aec323fe96";

        auto Settings() -> wire::CipherSettings {
            wire::CipherSettings settings;
            settings.set_algorithm(wire::CIPHER_ALGORITHM_RC6);
            settings.set_mode(wire::CIPHER_MODE_CBC);
            settings.set_padding(wire::PADDING_MODE_ZEROS);
            return settings;
        }

        auto WaitFor(const std::function<bool()> &done) -> bool {
            QElapsedTimer timer;
            timer.start();
            while (!done() && timer.elapsed() < 15000) {
                QCoreApplication::processEvents();
                QThread::msleep(5);
            }
            return done();
        }

        auto HasIncomingPreview(QQuickItem *item) -> bool {
            if (item->objectName() == "attachmentPreview" && item->window()) {
                const auto rect = item->mapRectToScene(item->boundingRect());
                return item->isVisible() && !rect.isEmpty() && rect.top() >= 0 &&
                       rect.bottom() <= item->window()->height() && rect.left() < item->window()->width() / 2;
            }
            return std::ranges::any_of(item->childItems(), HasIncomingPreview);
        }

        // Собеседник для проверки настоящих gRPC-потоков без RabbitMQ и PostgreSQL.
        class Peer final : public wire::AuthService::Service,
                           public wire::ChatService::Service,
                           public wire::ContactService::Service,
                           public wire::NotificationService::Service,
                           public wire::TransferService::Service {
        public:
            Peer() {
                grpc::ServerBuilder builder;
                int port = 0;
                builder.AddListeningPort("127.0.0.1:0", grpc::InsecureServerCredentials(), &port);
                builder.RegisterService(static_cast<wire::AuthService::Service *>(this));
                builder.RegisterService(static_cast<wire::ChatService::Service *>(this));
                builder.RegisterService(static_cast<wire::ContactService::Service *>(this));
                builder.RegisterService(static_cast<wire::NotificationService::Service *>(this));
                builder.RegisterService(static_cast<wire::TransferService::Service *>(this));
                server_ = builder.BuildAndStart();
                address = QString("127.0.0.1:%1").arg(port);
            }

            ~Peer() override {
                if (server_) {
                    server_->Shutdown(std::chrono::system_clock::now());
                }
            }

            auto Login(ServerContext *, const wire::LoginRequest *request, wire::AuthResponse *response) -> Status override {
                response->set_login(request->login());
                response->set_user_id(user_);
                response->set_access_token("test-token");
                return Status::OK;
            }

            auto Register(ServerContext *, const wire::RegisterRequest *request, wire::AuthResponse *response)
                -> Status override {
                response->set_login(request->login());
                response->set_user_id(user_);
                response->set_access_token("test-token");
                has_contact_ = false;
                has_chat_ = false;
                return Status::OK;
            }

            auto Logout(ServerContext *, const Empty *, Empty *) -> Status override {
                return Status::OK;
            }

            auto ListContacts(ServerContext *, const Empty *, wire::ListContactsResponse *response) -> Status override {
                if (invited_) {
                    auto *invite = response->add_invites();
                    invite->set_id(kId);
                    invite->set_from_login("bob");
                }
                if (!has_contact_) {
                    return Status::OK;
                }
                auto *contact = response->add_contacts();
                contact->set_login("bob");
                contact->set_user_id("bob-id");
                return Status::OK;
            }

            auto CreateInvite(ServerContext *, const wire::CreateInviteRequest *request, Empty *) -> Status override {
                EXPECT_EQ(request->login(), "bob");
                invited_ = true;
                return Status::OK;
            }

            auto RespondToInvite(ServerContext *, const wire::RespondToInviteRequest *request, Empty *) -> Status override {
                EXPECT_EQ(request->invite_id(), kId);
                invited_ = false;
                has_contact_ = request->accept();
                return Status::OK;
            }

            auto DeleteContact(ServerContext *, const wire::DeleteContactRequest *request, Empty *) -> Status override {
                EXPECT_EQ(request->user_id(), "bob-id");
                has_contact_ = false;
                return Status::OK;
            }

            auto CreateChat(ServerContext *, const wire::CreateChatRequest *request, wire::Chat *response)
                -> Status override {
                EXPECT_EQ(request->peer_user_id(), "bob-id");
                EXPECT_EQ(request->cipher().SerializeAsString(), Settings().SerializeAsString());
                has_chat_ = true;
                response->set_id(kChat);
                return Status::OK;
            }

            auto DeleteChat(ServerContext *, const wire::DeleteChatRequest *request, Empty *) -> Status override {
                EXPECT_EQ(request->chat_id(), kChat);
                has_chat_ = false;
                return Status::OK;
            }

            auto ListChats(ServerContext *, const Empty *, wire::ListChatsResponse *response) -> Status override {
                if (!has_chat_) {
                    return Status::OK;
                }
                auto *chat = response->add_chats();
                chat->set_id(kChat);
                chat->set_peer_login("bob");
                *chat->mutable_cipher() = Settings();
                chat->set_connected(connected_);
                return Status::OK;
            }

            auto JoinChat(ServerContext *, const wire::JoinChatRequest *, Empty *) -> Status override {
                connected_ = true;
                return Status::OK;
            }

            auto LeaveChat(ServerContext *, const wire::LeaveChatRequest *request, Empty *) -> Status override {
                both = request->both();
                connected_ = false;
                return Status::OK;
            }

            auto SendPublicKey(ServerContext *, const wire::SendPublicKeyRequest *request, Empty *) -> Status override {
                std::lock_guard lock(mutex_);
                exchange_.Accept(request->public_key());
                auto *key = notifications_.emplace_back().mutable_dh_public_key();
                key->set_chat_id(kChat);
                key->set_public_key(exchange_.PublicKey());
                return Status::OK;
            }

            auto Upload(ServerContext *, grpc::ServerReader<wire::Fragment> *stream, Empty *) -> Status override {
                api::TransferReader reader(api::IvSize(Settings()));
                api::EncryptedData encrypted;
                wire::Fragment fragment;
                while (stream->Read(&fragment)) {
                    reader.Read(fragment, encrypted);
                }
                if (!reader.IsComplete()) {
                    return Status::CANCELLED;
                }

                std::lock_guard lock(mutex_);
                auto message = Crypto::Decrypt(std::move(encrypted), Settings(), *exchange_.Key(), {}, {});
                auto answer = Crypto::Encrypt(message, Settings(), *exchange_.Key(), {}, {});
                api::TransferWriter writer(kChat, reader.Id(), answer);
                while (writer.Next(fragment)) {
                    fragments_.push_back(fragment);
                }
                return Status::OK;
            }

            auto Subscribe(ServerContext *context, const Empty *, grpc::ServerWriter<wire::Notification> *writer)
                -> Status override {
                return Listen(context, writer, notifications_);
            }

            auto Receive(ServerContext *context, const Empty *, grpc::ServerWriter<wire::Fragment> *writer)
                -> Status override {
                return Listen(context, writer, fragments_);
            }

            QString address;
            std::atomic_bool both = false;

        private:
            template<typename Event>
            auto Listen(ServerContext *context, grpc::ServerWriter<Event> *writer, std::deque<Event> &events) -> Status {
                context->AddInitialMetadata(api::STREAM_READY_METADATA_KEY, "1");
                writer->SendInitialMetadata();
                while (!context->IsCancelled()) {
                    std::this_thread::sleep_for(5ms);
                    std::lock_guard lock(mutex_);
                    if (!events.empty()) {
                        if (!writer->Write(events.front())) {
                            break;
                        }
                        events.pop_front();
                    }
                }
                return Status::OK;
            }

            std::unique_ptr<grpc::Server> server_;
            std::mutex mutex_;
            std::atomic_bool connected_ = false;
            std::atomic_bool invited_ = false;
            std::atomic_bool has_contact_ = true;
            std::atomic_bool has_chat_ = true;
            std::string user_ = QUuid::createUuid().toString().toStdString();
            KeyExchange exchange_;
            std::deque<wire::Notification> notifications_;
            std::deque<wire::Fragment> fragments_;
        };

    } // namespace

    TEST(ClientTest, RoundTripPreservesTrailingZeros) {
        KeyExchange alice;
        KeyExchange bob;
        alice.Accept(bob.PublicKey());
        bob.Accept(alice.PublicKey());
        ASSERT_TRUE(alice.Key());
        ASSERT_TRUE(bob.Key());
        EXPECT_EQ(alice.Key()->key, bob.Key()->key);
        EXPECT_EQ(alice.Key()->delta, bob.Key()->delta);
        EXPECT_EQ(alice.Key()->delta & 1u, 1u);
        EXPECT_FALSE(alice.Accept(bob.PublicKey()));

        const Message file{"тест.bin", QByteArray("abc\0\0", 5)};
        auto settings = Settings();
        for (int algorithm = 1; algorithm <= wire::CipherAlgorithm_MAX; ++algorithm) {
            settings.set_algorithm(static_cast<wire::CipherAlgorithm>(algorithm));
            for (int mode = 1; mode <= wire::CipherMode_MAX; ++mode) {
                settings.set_mode(static_cast<wire::CipherMode>(mode));
                for (int padding = 1; padding <= wire::PaddingMode_MAX; ++padding) {
                    settings.set_padding(static_cast<wire::PaddingMode>(padding));
                    auto data = Crypto::Encrypt(file, settings, *alice.Key(), {}, {});
                    EXPECT_EQ(data.iv.size(), api::IvSize(settings));
                    const auto result = Crypto::Decrypt(std::move(data), settings, *bob.Key(), {}, {});
                    EXPECT_EQ(result.name, file.name);
                    EXPECT_EQ(result.data, file.data);
                }
            }
        }
    }

    TEST(ClientTest, HistoryIsPagedAndScopedToOwner) {
        QTemporaryDir directory;
        ASSERT_TRUE(directory.isValid());
        History history(directory.path());
        history.Open(QUuid::createUuid().toString());

        for (int i = 0; i < 52; ++i) {
            history.Save("chat", QString::number(i), true, {{}, QByteArray::number(i)});
        }
        EXPECT_TRUE(history.Save("chat", "0", true, {}).isEmpty());
        const auto recent = history.Load("chat", 0);
        ASSERT_EQ(recent.rows.size(), 50);
        EXPECT_TRUE(recent.has_more);
        const auto first = recent.rows.front().toMap();
        EXPECT_EQ(first.value("text").toString(), "2");
        const auto older = history.Load("chat", first.value("row").toLongLong());
        EXPECT_EQ(older.rows.size(), 2);
        EXPECT_FALSE(older.has_more);
        EXPECT_FALSE(history.Load("chat", 51).has_more);
        history.Open(QUuid::createUuid().toString());
        EXPECT_TRUE(history.Load("chat", 0).rows.isEmpty());
    }

    TEST(ClientTest, CancelOneTransferAndWaitForKeyOnAnother) {
        Chat chat;
        chat.info.set_id(kChat);
        chat.info.set_connected(true);
        *chat.info.mutable_cipher() = Settings();
        KeyExchange peer;
        chat.exchange.emplace();
        peer.Accept(chat.exchange->PublicKey());

        const Message file{"file.bin", QByteArray(api::FRAGMENT_SIZE, 'x')};
        const auto encrypted = Crypto::Encrypt(file, Settings(), *peer.Key(), {}, {});
        api::TransferWriter first(kChat, kId, encrypted);
        api::TransferWriter second(kChat, kChat, encrypted);
        Transfers transfers;
        QString tag;
        int count = 0;
        QObject::connect(&transfers, &Transfers::ProgressChanged, [&] (QVariantList items) {
            if (tag.isEmpty() && !items.isEmpty()) {
                tag = items.first().toMap().value("tag").toString();
            }
        });
        QObject::connect(&transfers, &Transfers::Completed, [&] (QString, QString id, bool, Message message) {
            EXPECT_EQ(id, kChat);
            EXPECT_EQ(message.data, file.data);
            ++count;
        });

        wire::Fragment fragment;
        ASSERT_TRUE(first.Next(fragment));
        transfers.Receive(chat, fragment);
        ASSERT_TRUE(second.Next(fragment));
        transfers.Receive(chat, fragment);
        transfers.Cancel(tag);
        ASSERT_TRUE(first.Next(fragment));
        transfers.Receive(chat, fragment);
        ASSERT_TRUE(second.Next(fragment));
        transfers.Receive(chat, fragment);
        EXPECT_EQ(count, 0);

        chat.exchange->Accept(peer.PublicKey());
        chat.exchange->sent = true;
        transfers.ProvideKey(chat);
        EXPECT_TRUE(WaitFor([&] { return count == 1; }));
    }

    TEST(ClientTest, RegisterManageContactsAndCreateChat) {
        Peer server;
        QTemporaryDir directory;
        ASSERT_TRUE(directory.isValid());
        Client client(directory.path());
        const auto idle = [&] { return !client.property("busy").toBool(); };
        const auto invites = [&] { return client.property("invites").toList(); };
        const auto contacts = [&] { return client.property("contacts").toList(); };

        client.authenticate(server.address, "alice", "password", true);
        ASSERT_TRUE(WaitFor([&] { return idle() && client.property("online").toBool(); }));
        EXPECT_EQ(client.property("login").toString(), "alice");
        for (bool accept : {false, true}) {
            client.invite("bob");
            ASSERT_TRUE(WaitFor(idle));
            ASSERT_EQ(invites().size(), 1);
            client.respond(invites().first().toMap().value("id").toString(), accept);
            ASSERT_TRUE(WaitFor(idle));
            EXPECT_TRUE(invites().isEmpty());
            EXPECT_EQ(!contacts().isEmpty(), accept);
        }

        ASSERT_EQ(contacts().size(), 1);
        const auto user = contacts().first().toMap().value("id").toString();
        const auto settings = Settings();
        client.createChat(user, settings.algorithm(), settings.mode(), settings.padding());
        ASSERT_TRUE(WaitFor(idle));
        EXPECT_EQ(client.property("room").toMap().value("id").toString(), kChat);
        client.deleteChat();
        ASSERT_TRUE(WaitFor(idle));
        EXPECT_TRUE(client.property("room").toMap().isEmpty());
        client.deleteContact(user);
        ASSERT_TRUE(WaitFor(idle));
        EXPECT_TRUE(contacts().isEmpty());
        EXPECT_TRUE(client.property("error").toString().isEmpty());
    }

    TEST(ClientTest, CreateAndJoinChatOnRealServer) {
        const auto address = qEnvironmentVariable("KRYPTON_TEST_SERVER");
        if (address.isEmpty()) {
            GTEST_SKIP() << "Set KRYPTON_TEST_SERVER to a disposable server. The test registers two users.";
        }

        QTemporaryDir directory;
        ASSERT_TRUE(directory.isValid());
        Client alice(directory.filePath("alice"));
        Client bob(directory.filePath("bob"));
        const auto suffix = QUuid::createUuid().toString(QUuid::Id128).left(12);
        const auto idle = [&] { return !alice.property("busy").toBool() && !bob.property("busy").toBool(); };
        const auto errors = [&] {
            return (alice.property("error").toString() + " " + bob.property("error").toString()).toStdString();
        };
        const auto room = [] (const Client &client) { return client.property("room").toMap(); };

        alice.authenticate(address, "alice_" + suffix, QUuid::createUuid().toString(), true);
        bob.authenticate(address, "bob_" + suffix, QUuid::createUuid().toString(), true);
        ASSERT_TRUE(WaitFor([&] {
            return idle() && alice.property("online").toBool() && bob.property("online").toBool();
        })) << errors();

        alice.invite("bob_" + suffix);
        ASSERT_TRUE(WaitFor([&] { return idle() && bob.property("invites").toList().size() == 1; })) << errors();
        bob.respond(bob.property("invites").toList().first().toMap().value("id").toString(), true);
        ASSERT_TRUE(WaitFor([&] { return idle() && alice.property("contacts").toList().size() == 1; })) << errors();
        const auto peer = alice.property("contacts").toList().first().toMap().value("id").toString();

        for (auto algorithm : {wire::CIPHER_ALGORITHM_RC6, wire::CIPHER_ALGORITHM_MACGUFFIN}) {
            alice.createChat(peer, algorithm, wire::CIPHER_MODE_CBC, wire::PADDING_MODE_PKCS7);
            ASSERT_TRUE(WaitFor(idle));
            const auto id = room(alice).value("id").toString();
            ASSERT_FALSE(id.isEmpty()) << errors();
            ASSERT_TRUE(WaitFor([&] { return bob.property("chats").toList().size() == 1; })) << errors();
            bob.selectChat(id);
            ASSERT_EQ(room(bob).value("id").toString(), id);
            EXPECT_EQ(room(alice).value("cipher"), room(bob).value("cipher"));

            alice.join();
            bob.join();
            ASSERT_TRUE(WaitFor([&] {
                return idle() && room(alice).value("ready").toBool() && room(bob).value("ready").toBool();
            })) << errors();
            alice.sendText("Привет!");
            ASSERT_TRUE(WaitFor([&] { return idle() && bob.Messages()->rowCount() == 1; })) << errors();
            const auto row = bob.Messages()->index(0, 0).data(Qt::UserRole).toMap();
            EXPECT_EQ(row.value("text").toString(), "Привет!");

            bob.leave(true);
            ASSERT_TRUE(WaitFor([&] {
                return idle() && !room(alice).value("connected").toBool() && !room(bob).value("connected").toBool();
            })) << errors();
            alice.deleteChat();
            ASSERT_TRUE(WaitFor([&] { return idle() && room(alice).isEmpty() && room(bob).isEmpty(); })) << errors();
        }
    }

    TEST(ClientTest, LoginExchangeTextAndFileThenLeave) {
        Peer server;
        QTemporaryDir directory;
        ASSERT_TRUE(directory.isValid());
        Client client(directory.path());
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"client", QVariant::fromValue(&client)}});
        engine.load(QUrl::fromLocalFile(QDir::current().absoluteFilePath("Window.qml")));
        ASSERT_FALSE(engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        ASSERT_NE(window, nullptr);

        const auto capture = [window] (const QString &name) {
            const auto path = qEnvironmentVariable("KRYPTON_TEST_SCREENSHOTS");
            if (!path.isEmpty()) {
                QCoreApplication::processEvents();
                EXPECT_TRUE(window->grabWindow().save(path + "/" + name + ".png"));
            }
        };
        capture("login");

        const auto room = [&] { return client.property("room").toMap(); };
        const auto idle = [&] { return !client.property("busy").toBool(); };
        const auto error = [&] { return client.property("error").toString().toStdString(); };
        client.authenticate(server.address, "alice", "password", false);
        ASSERT_TRUE(WaitFor([&] { return idle() && !client.property("chats").toList().isEmpty(); })) << error();
        client.selectChat(kChat);
        client.join();
        ASSERT_TRUE(WaitFor([&] { return idle() && room().value("ready").toBool(); })) << error();

        auto *messages = client.Messages();
        client.sendText("Привет!");
        ASSERT_TRUE(WaitFor([&] { return messages->rowCount() == 2 && idle(); })) << error();
        for (int i = 0; i < 2; ++i) {
            const auto row = messages->index(i, 0).data(Qt::UserRole).toMap();
            EXPECT_EQ(row.value("text").toString(), "Привет!");
        }

        QTemporaryDir temp;
        ASSERT_TRUE(temp.isValid());
        QFile file(temp.filePath("sample.bin"));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        const QByteArray data("bin\0", 4);
        ASSERT_EQ(file.write(data), data.size());
        file.close();
        client.sendFile(QUrl::fromLocalFile(file.fileName()));
        ASSERT_TRUE(WaitFor([&] { return messages->rowCount() == 4 && idle(); })) << error();

        QImage image(640, 480, QImage::Format_RGB32);
        image.fill(QColor("#77e1c3"));
        const auto photo = temp.filePath("photo.png");
        ASSERT_TRUE(image.save(photo));
        client.sendFile(QUrl::fromLocalFile(photo));
        ASSERT_TRUE(WaitFor([&] { return messages->rowCount() == 6 && idle(); })) << error();
        const auto preview = messages->index(5, 0).data(Qt::UserRole).toMap().value("preview").toString();
        ASSERT_TRUE(preview.startsWith("data:image/png;base64,"));
        const auto png = QByteArray::fromBase64(preview.section(',', 1).toLatin1());
        EXPECT_EQ(QImage::fromData(png).size(), QSize(320, 240));
        ASSERT_TRUE(WaitFor([&] { return HasIncomingPreview(window->contentItem()); }));
        capture("chat");
        QFile copy(temp.filePath("copy.bin"));
        const auto row = messages->index(3, 0).data(Qt::UserRole).toMap();
        client.exportFile(row.value("row").toLongLong(), QUrl::fromLocalFile(copy.fileName()));
        ASSERT_TRUE(WaitFor(idle));
        ASSERT_TRUE(copy.open(QIODevice::ReadOnly)) << error();
        EXPECT_EQ(copy.readAll(), data);

        client.leave(true);
        ASSERT_TRUE(WaitFor([&] { return idle() && !room().value("connected").toBool(); }));
        EXPECT_TRUE(server.both);
        client.logout();
        ASSERT_TRUE(WaitFor([&] { return idle() && client.property("login").toString().isEmpty(); }));
        EXPECT_TRUE(error().empty()) << error();
    }

} // namespace krypton::client

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QStandardPaths::setTestModeEnabled(true);
#ifdef Q_OS_WIN
    if (app.platformName() == "offscreen") {
        const auto fonts = qEnvironmentVariable("WINDIR") + "/Fonts/";
        QFontDatabase::addApplicationFont(fonts + "segoeui.ttf");
        QFontDatabase::addApplicationFont(fonts + "segoeuib.ttf");
        app.setFont(QFont("Segoe UI"));
    }
#endif
    QQuickStyle::setStyle("Fusion");
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
