CC        := gcc
CFLAGS    := -Wall -Wextra -std=c11 -O2 -Iinclude
BUILD_DIR := build
SRC_DIR   := src
SRCS      := $(SRC_DIR)/main.c $(SRC_DIR)/auth.c $(SRC_DIR)/db.c $(SRC_DIR)/http.c $(SRC_DIR)/json.c $(SRC_DIR)/routes.c
OBJS      := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SRCS))

ifeq ($(OS),Windows_NT)
  LDFLAGS   := -lsqlite3 -lws2_32 -ladvapi32
  TARGET    := $(BUILD_DIR)/journal_todo.exe
  MKDIR_CMD  = @if not exist "$(BUILD_DIR)" mkdir "$(BUILD_DIR)"
  RM_CMD     = @if exist "$(BUILD_DIR)" rmdir /s /q "$(BUILD_DIR)"
else
  CFLAGS    += -D_POSIX_C_SOURCE=200809L
  LDFLAGS   := -lsqlite3 -lpthread
  TARGET    := $(BUILD_DIR)/journal_todo
  MKDIR_CMD  = @mkdir -p "$(BUILD_DIR)"
  RM_CMD     = @rm -rf "$(BUILD_DIR)"
endif

.PHONY: all run clean

all: $(TARGET)

$(BUILD_DIR):
	$(MKDIR_CMD)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

run: $(TARGET)
	$(TARGET)

clean:
	$(RM_CMD)
