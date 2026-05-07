CC      = gcc
CFLAGS  = -Wall -Wextra -g -Isrc -Isrc/common -pthread
LDFLAGS = -pthread

SRC_DIR = src
OBJ_DIR = build

SRCS = $(SRC_DIR)/main.c \
       $(SRC_DIR)/producer.c \
       $(SRC_DIR)/consumer.c \
       $(SRC_DIR)/buffer.c \
       $(SRC_DIR)/deadlock.c \
       $(SRC_DIR)/config_parser.c \
       $(SRC_DIR)/stats.c \
       $(SRC_DIR)/common/utils.c

OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))

TARGET = sim

.PHONY: all clean run exp1 exp2 exp3 exp4 exp5

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^
	@echo "Build complete → ./$(TARGET)"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/common/%.o: $(SRC_DIR)/common/%.c
	@mkdir -p $(OBJ_DIR)/common
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR) $(TARGET)

# ── Run shortcuts ──────────────────────────────────────────────
run:   all
	./$(TARGET) configs/default.conf

exp1:  all
	./$(TARGET) configs/exp1_low_load.conf

exp2:  all
	./$(TARGET) configs/exp2_high_load.conf

exp3:  all
	./$(TARGET) configs/exp3_deadlock.conf

exp4:  all
	./$(TARGET) configs/exp4_bottleneck.conf

exp5:  all
	./$(TARGET) configs/exp5_circular.conf
