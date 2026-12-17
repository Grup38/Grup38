/*
 * main.c - Programın giriş noktası
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Kullanım: ./uretici_tuketici <config_dosyasi>
 *
 * Akış:
 *   1) Config dosyasını oku
 *   2) Tamponları oluştur
 *   3) Her üretici/tüketici için bir thread başlat
 *   4) Config'teki süre (t) kadar bekle
 *   5) Tamponları kapat, tüm thread'lerin bitmesini bekle (join)
 *   6) Özet bilgileri yazdır ve kaynakları serbest bırak
 */
#include <stdio.h>
#include <pthread.h>
#include "config.h"
#include "buffer.h"
#include "isci.h"
#include "utils.h"

/* Büyük diziler static: main'in yığınına (stack) değil kalıcı belleğe konur */
static Yapilandirma cfg;
static Tampon       tamponlar[MAKS_TAMPON];
static IsciBilgi    isciler[MAKS_THREAD];
static pthread_t    thread_idleri[MAKS_THREAD];

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Kullanım: %s <config_dosyasi>\n", argv[0]);
        return 1;
    }

    /* 1) Config dosyasını oku */
    if (config_oku(argv[1], &cfg) != 0) {
        fprintf(stderr, "Config dosyası okunamadı, program sonlandırılıyor.\n");
        return 1;
    }
    config_yazdir(&cfg);
    zaman_baslat();

    /* 2) Tamponları oluştur */
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        if (tampon_baslat(&tamponlar[i], cfg.tamponlar[i].ad, cfg.tamponlar[i].kapasite) != 0) {
            return 1;
        }
    }

    /* 3) Thread'leri başlat */
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        const ThreadAyar *ayar = &cfg.threadler[i];
        IsciBilgi *bilgi = &isciler[i];

        bilgi->ayar  = ayar;
        bilgi->no    = i + 1;
        bilgi->girdi = (ayar->girdi_tampon >= 0) ? &tamponlar[ayar->girdi_tampon] : NULL;
        bilgi->cikti = (ayar->cikti_tampon >= 0) ? &tamponlar[ayar->cikti_tampon] : NULL;
        bilgi->islem_sayisi = 0;

        /* Türüne göre hangi fonksiyonu çalıştıracağını seç */
        void *(*fonksiyon)(void *) =
            (ayar->tur == THREAD_URETICI) ? uretici_calis : tuketici_calis;

        if (pthread_create(&thread_idleri[i], NULL, fonksiyon, bilgi) != 0) {
            fprintf(stderr, "%s thread'i oluşturulamadı\n", ayar->ad);
            return 1;
        }
    }

    /* 4) Config'teki süre kadar bekle (ana thread uyur, işçiler çalışır) */
    ms_uyu(cfg.calisma_suresi_sn * 1000);
    log_yaz("=== Süre doldu (%d sn), program durduruluyor ===", cfg.calisma_suresi_sn);

    /* 5) Tamponları kapat: bekleyen tüm thread'ler uyanıp döngüden çıkar */
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        tampon_kapat(&tamponlar[i]);
    }
    /* join: thread bitene kadar bekle */
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        pthread_join(thread_idleri[i], NULL);
    }

    /* 6) Özet */
    printf("\n============== ÖZET ==============\n");
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        printf("  %-4s %s %ld öğe\n", isciler[i].ayar->ad,
               isciler[i].ayar->tur == THREAD_URETICI ? "üretti :" : "tüketti:",
               isciler[i].islem_sayisi);
    }
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        printf("  %s tamponunda kalan: %d öğe\n", tamponlar[i].ad, tamponlar[i].sayi);
        tampon_yok_et(&tamponlar[i]);
    }
    printf("==================================\n");
    return 0;
}