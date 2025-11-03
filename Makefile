TARGET = bmpfs
CC = gcc

CFLAGS = -Wall -O2 -std=c11 -D_DEFAULT_SOURCE `pkg-config fuse3 --cflags`
LDFLAGS = -lz -lsodium `pkg-config fuse3 --libs`

SRC_DIR = src
SRC_SOURCES = $(SRC_DIR)/sources
SRC_HEADERS = $(SRC_DIR)/headers
BUILD_DIR = build

SRCS = $(SRC_SOURCES)/bmp_utils.c \
       $(SRC_SOURCES)/compress.c \
       $(SRC_SOURCES)/crypto.c \
       $(SRC_SOURCES)/fs.c \
       $(SRC_SOURCES)/stego.c \
       $(SRC_DIR)/main.c

OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(SRC_HEADERS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

run: all
	./$(TARGET)

.PHONY: all clean run

