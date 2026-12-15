/*
 * main.c - Programın giriş noktası
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Şimdilik sadece derleme düzeninin (Makefile) çalıştığını test ediyoruz.
 */
#include <stdio.h>

int main(int argc, char *argv[])
{
    printf("Grup 38 - Uretici/Tuketici projesi derlendi!\n");

    /* Komut satırından bir config dosyası verildiyse adını yazdır */
    if (argc > 1) {
        printf("Config dosyasi: %s\n", argv[1]);
    }

    return 0;
}