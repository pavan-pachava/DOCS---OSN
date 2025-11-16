# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -pthread -g
LDFLAGS = -pthread

# Source files
COMMON_SRC = common.c
NM_SRC = name_server.c
SS_SRC = storage_server.c
CLIENT_SRC = client.c

# Object files
COMMON_OBJ = $(COMMON_SRC:.c=.o)
NM_OBJ = $(NM_SRC:.c=.o)
SS_OBJ = $(SS_SRC:.c=.o)
CLIENT_OBJ = $(CLIENT_SRC:.c=.o)

# Executables
NM_BIN = name_server
SS_BIN = storage_server
CLIENT_BIN = client

# Default target
all: $(NM_BIN) $(SS_BIN) $(CLIENT_BIN)

# Build Name Server
$(NM_BIN): $(NM_OBJ) $(COMMON_OBJ)
	$(CC) $(LDFLAGS) -o $@ $^

# Build Storage Server
$(SS_BIN): $(SS_OBJ) $(COMMON_OBJ)
	$(CC) $(LDFLAGS) -o $@ $^

# Build Client
$(CLIENT_BIN): $(CLIENT_OBJ) $(COMMON_OBJ)
	$(CC) $(LDFLAGS) -o $@ $^

# Compile source files
%.o: %.c common.h
	$(CC) $(CFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	rm -f *.o $(NM_BIN) $(SS_BIN) $(CLIENT_BIN)
	rm -rf storage/

# Run Name Server
run-nm:
	./$(NM_BIN) 8080

# Run Storage Server (example)
run-ss:
	./$(SS_BIN) 127.0.0.1 8080 9001

# Run Client
run-client:
	./$(CLIENT_BIN) 127.0.0.1 8080

# Setup storage directory
setup:
	mkdir -p storage

.PHONY: all clean run-nm run-ss run-client setup
