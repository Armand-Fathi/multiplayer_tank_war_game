# ======= config =======
CLIENT_DIR_UDP := client/one-to-one-udp-multiplayer_tank_war_game
CLIENT_DIR_TCP_1 := client/one-to-one-TCP-multiplayer_tank_war_game
CLIENT_DIR_TCP_MANY := client/multi-to-one-TCP-multiplayer_tank_war_game

CLIENT_BUILD_UDP := $(CLIENT_DIR_UDP)/build
CLIENT_BUILD_TCP_1 := $(CLIENT_DIR_TCP_1)/build
CLIENT_BUILD_TCP_MANY := $(CLIENT_DIR_TCP_MANY)/build

CLIENT_BIN_UDP := $(CLIENT_BUILD_UDP)/multiplayer_tank_war_game
CLIENT_BIN_TCP_1 := $(CLIENT_BUILD_TCP_1)/multiplayer_tank_war_game
CLIENT_BIN_TCP_MANY := $(CLIENT_BUILD_TCP_MANY)/multiplayer_tank_war_game

SERVER_DIR := server
SERVER_BIN_UDP := $(SERVER_DIR)/server_udp_game
SERVER_BIN_TCP_1 := $(SERVER_DIR)/server_tcp_game
SERVER_BIN_TCP_MANY := $(SERVER_DIR)/server_tcp_multiclient_game

JOBS := $(shell nproc)

# ======= targets =======
.PHONY: all client_UDP client_TCP_1 client_TCP_MANY server_UDP server_TCP_1 server_TCP_MANY clean run_server_UDP run_server_TCP_1 run_server_TCP_MANY run_client_UDP run_client_TCP_1 run_client_TCP_MANY

all: server_UDP server_TCP_1 server_TCP_MANY client_UDP client_TCP_1 client_TCP_MANY
	@echo "===== BUILD ALL DONE ====="

# ---- server UDP (pure C, no Qt) ----
server_UDP:
	@echo ">>> Building UDP server"
	gcc -O2 -Wall -Wextra -std=c11 \
		$(SERVER_DIR)/server_udp_game.c \
		-o $(SERVER_BIN_UDP)

# ---- server TCP (one-to-one, pure C) ----
server_TCP_1:
	@echo ">>> Building one-to-one TCP server"
	gcc -O2 -Wall -Wextra -std=c11 \
		$(SERVER_DIR)/server_tcp_game.c \
		-o $(SERVER_BIN_TCP_1)

# ---- server TCP (multi-to-one, pure C) ----
server_TCP_MANY:
	@echo ">>> Building multi-to-one TCP server"
	gcc -O2 -Wall -Wextra -std=c11 \
		$(SERVER_DIR)/server_tcp_multiclient_game.c \
		-o $(SERVER_BIN_TCP_MANY)

# ---- client UDP (Qt, via CMake) ----
client_UDP:
	@echo ">>> Building UDP client (Qt)"
	mkdir -p $(CLIENT_BUILD_UDP)
	cd $(CLIENT_BUILD_UDP) && cmake ..
	cmake --build $(CLIENT_BUILD_UDP) -j$(JOBS)

# ---- client TCP (one-to-one, Qt, via CMake) ----
client_TCP_1:
	@echo ">>> Building one-to-one TCP client (Qt)"
	mkdir -p $(CLIENT_BUILD_TCP_1)
	cd $(CLIENT_BUILD_TCP_1) && cmake ..
	cmake --build $(CLIENT_BUILD_TCP_1) -j$(JOBS)

# ---- client TCP (multi-to-one, Qt, via CMake) ----
client_TCP_MANY:
	@echo ">>> Building multi-to-one TCP client (Qt)"
	mkdir -p $(CLIENT_BUILD_TCP_MANY)
	cd $(CLIENT_BUILD_TCP_MANY) && cmake ..
	cmake --build $(CLIENT_BUILD_TCP_MANY) -j$(JOBS)

# ---- run helpers ----
run_server_UDP:
	./$(SERVER_BIN_UDP)

run_server_TCP_1:
	./$(SERVER_BIN_TCP_1)

run_server_TCP_MANY:
	./$(SERVER_BIN_TCP_MANY)

run_client_UDP:
	./$(CLIENT_BIN_UDP)

run_client_TCP_1:
	./$(CLIENT_BIN_TCP_1)

run_client_TCP_MANY:
	./$(CLIENT_BIN_TCP_MANY)

clean:
	rm -rf $(CLIENT_BUILD_UDP) $(CLIENT_BUILD_TCP_1) $(CLIENT_BUILD_TCP_MANY) $(SERVER_BIN_UDP) $(SERVER_BIN_TCP_1) $(SERVER_BIN_TCP_MANY)
	@echo "Cleaned up build files."

