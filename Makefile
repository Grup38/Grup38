CC = gcc
CFLAGS = -Wall -Wextra -g -pthread -Isrc -Isrc/common
LDFLAGS = -pthread

SRCS = $(wildcard src/*.c) $(wildcard src/common/*.c)
OBJS = $(patsubst src/%.c, build/%.o, $(SRCS))
TARGET = uretici_tuketici

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# deney 3 kilitlenme loglari icin ayrica -q olmadan da calistirilir
deneyler: $(TARGET)
	@mkdir -p ciktilar
	./$(TARGET) -q config/deney1.cfg | tee ciktilar/deney1.txt
	./$(TARGET) -q config/deney2.cfg | tee ciktilar/deney2.txt
	./$(TARGET) -q config/deney3.cfg | tee ciktilar/deney3.txt
	./$(TARGET) -q config/deney4.cfg | tee ciktilar/deney4.txt
	./$(TARGET) -q config/deney5.cfg | tee ciktilar/deney5.txt
	./$(TARGET) config/deney3.cfg > ciktilar/deney3_ayrintili.txt

clean:
	rm -rf build $(TARGET)

.PHONY: all clean deneyler
