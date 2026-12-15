# Grup 38 - İşletim Sistemleri Dönem Projesi Makefile

# Derleyici ve derleme bayrakları
CC      = gcc
CFLAGS  = -Wall -Wextra -g -pthread -Isrc -Isrc/common
LDFLAGS = -pthread

# src ve src/common altındaki tüm .c dosyaları otomatik bulunur
SRCS   = $(wildcard src/*.c) $(wildcard src/common/*.c)
OBJS   = $(patsubst src/%.c, build/%.o, $(SRCS))
TARGET = uretici_tuketici

# Varsayılan hedef: "make" yazınca bu çalışır
all: $(TARGET)

# Tüm .o dosyalarını bağlayıp çalıştırılabilir dosyayı üret
$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

# Her .c dosyasını build klasörüne .o olarak derle
build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Derleme çıktılarını temizle
clean:
	rm -rf build $(TARGET)

.PHONY: all clean