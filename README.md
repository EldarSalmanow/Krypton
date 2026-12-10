# Krypton
Course work on the course "Cryptography Basics" of Moscow Aviation Institute (MAI)

## Run locally

On a fresh checkout, install the dependencies with `conan install external -s:h build_type=Debug --build=missing`. Configure an MSVC x64 Debug profile with `external/build/generators/conan_toolchain.cmake`.

Build the server from the project root.

```powershell
cmake --build cmake-build-server --config Debug --target krypton_server
```

With Docker Desktop running, start the dependencies and then launch the server.

```powershell
docker compose up -d --wait
.\scripts\run_server.ps1
```

The server listens at `127.0.0.1:50051` and creates its tables in PostgreSQL on startup.

Build the `krypton_client` target in CLion with a profile that points `Qt6_ROOT` to your Qt 6.5+ installation. Set the Qt `bin` directory in the profile's Qt settings for running the client on Windows. For a server-only profile, set `-DKRYPTON_BUILD_CLIENT=OFF`.

With the server running, launch the built client from the project root.

```powershell
.\scripts\run_client.ps1
```

Both scripts accept `-Executable` for a binary built in another directory. The client script accepts `-QtDirectory` for a different Qt installation.

The Compose services listen on localhost. PostgreSQL uses port `5433`. RabbitMQ uses AMQP port `5672` and exposes the management console on `http://127.0.0.1:15672`. Both use `krypton` / `krypton_dev` for local development.

For the `krypton_server` run configuration in CLion, use the project root as the working directory and add `--overlay apps/server/configs/server.dev.yml` to the program arguments.

Stop the server with Ctrl+C. Use `docker compose down` to stop the services. PostgreSQL and RabbitMQ data are stored in named volumes.

The server initializes the current schema on startup and uses separate queues for the current cipher-fragment format.

# TODO

### DevOps
- [x] setup libsodium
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
