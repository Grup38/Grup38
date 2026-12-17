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

# Tüm deneyleri sırayla çalıştırır (her biri 60 sn, toplam ~5 dk).
# -q: sessiz mod; çıktılar hem ekrana hem ciktilar/ klasörüne yazılır (tee).
# Deney 3 ayrıntılı logla çalıştırılır (kilitlenme olayları görünsün diye).
deneyler: $(TARGET)
	@mkdir -p ciktilar
	./$(TARGET) -q config/deney1.cfg | tee ciktilar/deney1.txt
	./$(TARGET) -q config/deney2.cfg | tee ciktilar/deney2.txt
	./$(TARGET) config/deney3.cfg > ciktilar/deney3.txt; tail -45 ciktilar/deney3.txt
	./$(TARGET) -q config/deney4.cfg | tee ciktilar/deney4.txt
	./$(TARGET) -q config/deney5.cfg | tee ciktilar/deney5.txt

# Derleme çıktılarını temizle
clean:
	rm -rf build $(TARGET)

.PHONY: all clean deneyler
