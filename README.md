# Krypton
Course work on the course "Cryptography Basics" of Moscow Aviation Institute (MAI)

## Run locally

On a fresh checkout, install the dependencies with `conan install external -s:h build_type=Debug --build=missing`. Configure an MSVC x64 Debug profile with `external/build/generators/conan_toolchain.cmake`. The client profile needs `Qt6_DIR` pointing to the Qt CMake package. A server-only profile can use `-DKRYPTON_BUILD_CLIENT=OFF`.

For existing CMake profiles, build both targets from the project root.

```powershell
cmake --build cmake-build-server --config Debug --target krypton_server
cmake --build cmake-build-debug-visual-studio --config Debug --target krypton_client
```

With Docker Desktop running, start the dependencies and then launch the server.

```powershell
docker compose up -d --wait
.\scripts\run_server.ps1
```

The server listens at `127.0.0.1:50051` and creates its tables in PostgreSQL on startup. Open another PowerShell window from the project root to run the client.

```powershell
.\scripts\run_client.ps1
```

Both launch scripts accept `-Executable` for binaries built in another directory. The client script accepts `-QtDirectory` for another Qt installation.

The Compose services listen on localhost. PostgreSQL uses port `5433`. RabbitMQ uses AMQP port `5672` and exposes the management console on `http://127.0.0.1:15672`. Both use `krypton` / `krypton_dev` for local development.

For the `krypton_server` run configuration in CLion, use the project root as the working directory and add `--overlay apps/server/configs/server.dev.yml` to the program arguments.

Stop the server with Ctrl+C. Use `docker compose down` to stop the services. PostgreSQL and RabbitMQ data are stored in named volumes.

Build the client and server from the same revision. Use a fresh PostgreSQL database when upgrading from the chat schema that used different cipher values.

# TODO

### DevOps
- [x] setup libsodium
- [] setup Qt
- [x] setup Docker Compose
- [] add clang format
- [] add clang tidy
- [] setup CI pipeline

### Core
- [x] Implement Argon2id password hashing and SHA-256 token digests.
- [x] Test password verification, salt generation, SHA-256 and random tokens.
- [x] Keep `Krypton::Core` and group implementations into cipher and hashing modules.

### Server
- [x] Use [rabbitmq-c](https://github.com/alanxz/rabbitmq-c) for RabbitMQ connections, publishing and consuming.
- [x] Replace `event_hub` with per-user queues for chat events, contacts and public key exchange. RabbitMQ carries cipher transfers.
- [x] Use Core for password hashing, token generation and token digests.
- [x] Use a shared PostgreSQL connection pool for direct SQL queries and transactions.
- [x] Keep SQL and row mapping for users, contacts and chats in repositories.
- [x] Put configuration, dependency wiring and shutdown in the application module. The RPC module exposes the gRPC endpoints.

### Client
- [] how to push password in register & login actions: after hashing or not?
