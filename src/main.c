/*
 * main.c - Programın giriş noktası
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Kullanım: ./uretici_tuketici <config_dosyasi>
 * Şimdilik config dosyasını okuyup özetini ekrana yazıyoruz.
 */
#include <stdio.h>
#include "config.h"

int main(int argc, char *argv[])
{
    /* Config dosyası verilmediyse kullanım bilgisini göster ve çık */
    if (argc < 2) {
        fprintf(stderr, "Kullanım: %s <config_dosyasi>\n", argv[0]);
        return 1;
    }

    Yapilandirma cfg;
    if (config_oku(argv[1], &cfg) != 0) {
        fprintf(stderr, "Config dosyası okunamadı, program sonlandırılıyor.\n");
        return 1;
    }

    config_yazdir(&cfg);
    return 0;
}