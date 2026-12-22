BUILD_TYPE ?= Debug
BUILD_DIR  ?= build
EXTERNAL_DIR ?= external
QT_ROOT    ?= $(Qt6_ROOT)
COMPOSE    ?= docker-compose.yaml
SERVER_ARGS ?= --config ./configs/server.yml --overlay ./configs/server.dev.yml
CLIENT_ARGS ?= --config ./configs/client.yml --overlay ./configs/client.dev.yml

ifeq ($(OS),Windows_NT)
    EXE := .exe
else
    EXE :=
endif

TOOLCHAIN  = $(firstword $(wildcard \
    $(EXTERNAL_DIR)/conan_toolchain.cmake \
    $(EXTERNAL_DIR)/generators/conan_toolchain.cmake \
    $(EXTERNAL_DIR)/build/generators/conan_toolchain.cmake \
    $(EXTERNAL_DIR)/$(BUILD_TYPE)/generators/conan_toolchain.cmake))

SERVER_BIN = $(firstword $(wildcard \
    $(BUILD_DIR)/apps/server/$(BUILD_TYPE)/krypton_server$(EXE) \
    $(BUILD_DIR)/apps/server/krypton_server$(EXE)))

CLIENT_BIN = $(firstword $(wildcard \
    $(BUILD_DIR)/apps/client/$(BUILD_TYPE)/krypton_client$(EXE) \
    $(BUILD_DIR)/apps/client/krypton_client$(EXE)))

QT_FLAG = $(if $(QT_ROOT),-DQt6_ROOT="$(QT_ROOT)",)

.DEFAULT_GOAL := help
.PHONY: help install build test run-server run-client up down clean

help:
	@echo "Krypton dev commands (BUILD_TYPE=$(BUILD_TYPE)):"
	@echo "  make install      - Install dependencies via Conan"
	@echo "  make build        - Configure CMake and compile all targets"
	@echo "  make test         - Run unit tests (CTest)"
	@echo "  make run-server   - Run server (pass flags via SERVER_ARGS=\"...\")"
	@echo "  make run-client   - Run desktop Qt client"
	@echo "  make up / down    - Start/stop PostgreSQL & RabbitMQ via Docker"
	@echo "  make clean        - Remove build directory"

install:
	conan install . --build=missing -s build_type=$(BUILD_TYPE) -s compiler.cppstd=20

build:
	@if [ -z "$(TOOLCHAIN)" ]; then echo "Run 'make install' first" && exit 1; fi
	cmake -B $(BUILD_DIR) -S . -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=$(BUILD_TYPE) -DCMAKE_TOOLCHAIN_FILE="$(TOOLCHAIN)" $(QT_FLAG)
	cmake --build $(BUILD_DIR) --config $(BUILD_TYPE)

test:
	ctest --test-dir $(BUILD_DIR) -C $(BUILD_TYPE) --output-on-failure

run-server:
	"$(SERVER_BIN)" $(SERVER_ARGS)

run-client:
	"$(CLIENT_BIN)" $(CLIENT_ARGS)

up:
	docker compose -f $(COMPOSE) up -d

down:
	docker compose -f $(COMPOSE) down

clean:
	cmake -E rm -rf $(BUILD_DIR)
