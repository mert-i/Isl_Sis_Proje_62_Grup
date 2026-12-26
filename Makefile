# Derleyici ve C11/pthread derleme bayrakları
CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -pthread -Isrc
LDFLAGS := -pthread

# Hedef çalıştırılabilir dosya ve nesne dosyaları dizini
TARGET    := sim
BUILD_DIR := build

# Kaynak ve nesne dosyaları
SRCS := src/main.c \
        src/producer.c \
        src/consumer.c \
        src/common/utils.c \
        src/common/config.c \
        src/common/logger.c \
        src/common/sync.c \
        src/common/buffer.c \
        src/common/deadlock.c \
        src/common/metrics.c
OBJS := $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SRCS))

.PHONY: all clean test deneyler teslim

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(TARGET) $(LDFLAGS)

# Başlık dosyası değişikliklerinde ilgili .o dosyalarının yeniden derlenmesini sağla
$(BUILD_DIR)/main.o: src/main.c src/producer.h src/consumer.h \
                     src/common/buffer.h src/common/config.h \
                     src/common/deadlock.h src/common/logger.h \
                     src/common/metrics.h src/common/sync.h \
                     src/common/task.h src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/producer.o: src/producer.c src/producer.h src/common/task.h \
                         src/common/buffer.h src/common/config.h \
                         src/common/logger.h src/common/sync.h \
                         src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/consumer.o: src/consumer.c src/consumer.h src/common/task.h \
                         src/common/buffer.h src/common/config.h \
                         src/common/logger.h src/common/sync.h \
                         src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/common/utils.o: src/common/utils.c src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/common/config.o: src/common/config.c src/common/config.h \
                              src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/common/logger.o: src/common/logger.c src/common/logger.h \
                              src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/common/sync.o: src/common/sync.c src/common/sync.h \
                            src/common/config.h src/common/logger.h \
                            src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/common/buffer.o: src/common/buffer.c src/common/buffer.h \
                              src/common/config.h src/common/logger.h \
                              src/common/sync.h src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/common/deadlock.o: src/common/deadlock.c src/common/deadlock.h \
                                src/common/buffer.h src/common/config.h \
                                src/common/logger.h src/common/sync.h \
                                src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/common/metrics.o: src/common/metrics.c src/common/metrics.h \
                               src/common/buffer.h src/common/config.h \
                               src/common/deadlock.h src/common/logger.h \
                               src/common/sync.h src/common/task.h \
                               src/common/utils.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) build_tsan $(TARGET) sim_tsan

test: $(TARGET)
	bash tests/test_calistir.sh

deneyler:
	bash deneyleri_calistir.sh

teslim:
	bash teslim_paketi.sh
