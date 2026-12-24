/*
 * main.c - Programın giriş noktası
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Kullanım: ./uretici_tuketici [-q] <config_dosyasi>
 *   -q : sessiz mod. Üretme/tüketme/kilit olayları loglanmaz; yalnızca
 *        kilitlenme dedektörünün raporları ve sonuç raporu yazılır.
 *        Uzun deneylerde çıktının çok büyümemesi için kullanılır.
 *
 * Akış:
 *   1) Config dosyasını oku
 *   2) Kayıt tablosunu ve tamponları hazırla
 *   3) Kilitlenme dedektörünü ve her üretici/tüketici için bir thread başlat
 *   4) Config'teki süre (t) kadar bekle
 *   5) Kapanışı başlat, tamponları kapat, tüm thread'lerin bitmesini bekle
 *   6) Performans raporunu yazdır ve kaynakları serbest bırak
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include "config.h"
#include "buffer.h"
#include "isci.h"
#include "kilit.h"
#include "deadlock.h"
#include "metrik.h"
#include "utils.h"

/* Büyük diziler static: main'in yığınına (stack) değil kalıcı belleğe konur */
static Yapilandirma cfg;
static Tampon       tamponlar[MAKS_TAMPON];
static IsciBilgi    isciler[MAKS_THREAD];
static pthread_t    thread_idleri[MAKS_THREAD];

/*
 * Başlatma sırasında bir hata olursa çağrılır: o ana kadar başlatılmış
 * thread'leri durdurur, bekler ve oluşturulmuş tamponları serbest bırakır.
 */
static void yarida_kapat(int tampon_sayisi, int thread_sayisi,
                         const pthread_t *dedektor)
{
    kapanisi_baslat();
    for (int i = 0; i < tampon_sayisi; i++) {
        tampon_kapat(&tamponlar[i]);
    }
    for (int i = 0; i < thread_sayisi; i++) {
        pthread_join(thread_idleri[i], NULL);
    }
    if (dedektor != NULL) {                 /* NULL: dedektör hiç başlatılmadı */
        pthread_join(*dedektor, NULL);
    }
    for (int i = 0; i < tampon_sayisi; i++) {
        tampon_yok_et(&tamponlar[i]);
    }
    zaman_bitir();
}

int main(int argc, char *argv[])
{
    /* Komut satırı: [-q] <config_dosyasi> */
    const char *config_yolu = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-q") == 0) {
            ayrintili_log_ayarla(0);        /* Sessiz mod */
        } else if (argv[i][0] == '-') {
            /* '-' ile başlayan ama tanınmayan seçenek: dosya adı sanılmasın */
            fprintf(stderr, "Bilinmeyen seçenek: %s\n", argv[i]);
            fprintf(stderr, "Kullanım: %s [-q] <config_dosyasi>\n", argv[0]);
            return 1;
        } else if (config_yolu != NULL) {
            fprintf(stderr, "Yalnızca bir config dosyası verilebilir\n");
            return 1;
        } else {
            config_yolu = argv[i];
        }
    }
    if (config_yolu == NULL) {
        fprintf(stderr, "Kullanım: %s [-q] <config_dosyasi>\n", argv[0]);
        return 1;
    }

    /* 1) Config dosyasını oku */
    if (config_oku(config_yolu, &cfg) != 0) {
        fprintf(stderr, "Config dosyası okunamadı, program sonlandırılıyor.\n");
        return 1;
    }
    config_yazdir(&cfg);
    zaman_baslat();

    /* 2) Kayıt tablosu ve tamponlar */
    izleme_baslat(&cfg);
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        if (tampon_baslat(&tamponlar[i], cfg.tamponlar[i].ad, cfg.tamponlar[i].kapasite) != 0) {
            yarida_kapat(i, 0, NULL);       /* Önceki tamponları serbest bırak */
            return 1;
        }
    }

    /* 3a) Her thread'in görev bilgisini hazırla ve rolünü kayda geçir.
     *     Dedektör, rolleri (hangi tampondan okuyup hangisine yazdığı) eksiksiz
     *     görebilsin diye bu adım dedektör başlatılmadan ÖNCE yapılır. */
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        const ThreadAyar *ayar = &cfg.threadler[i];
        IsciBilgi *bilgi = &isciler[i];

        bilgi->ayar  = ayar;
        bilgi->no    = i + 1;
        bilgi->id    = i;                  /* Kayıt tablosundaki satırı */
        bilgi->ic_ice_kilit = cfg.kilitlenme_modu;
        bilgi->girdi = (ayar->girdi_tampon >= 0) ? &tamponlar[ayar->girdi_tampon] : NULL;
        bilgi->cikti = (ayar->cikti_tampon >= 0) ? &tamponlar[ayar->cikti_tampon] : NULL;
        bilgi->islem_sayisi  = 0;
        bilgi->kurban_sayisi = 0;
        bilgi->yolda_kalan   = 0;

        izleme_rol_ayarla(i,
                          bilgi->girdi ? &bilgi->girdi->kilit : NULL,
                          bilgi->cikti ? &bilgi->cikti->kilit : NULL);
    }

    /* 3b) Kilitlenme dedektörünü başlat */
    pthread_t dedektor;
    if (pthread_create(&dedektor, NULL, dedektor_calis, NULL) != 0) {
        fprintf(stderr, "Dedektör thread'i oluşturulamadı\n");
        yarida_kapat(cfg.tampon_sayisi, 0, NULL);
        return 1;
    }

    /* 3c) Üretici ve tüketici thread'lerini başlat */
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        /* Türüne göre hangi fonksiyonu çalıştıracağını seç */
        void *(*fonksiyon)(void *) =
            (cfg.threadler[i].tur == THREAD_URETICI) ? uretici_calis : tuketici_calis;

        if (pthread_create(&thread_idleri[i], NULL, fonksiyon, &isciler[i]) != 0) {
            fprintf(stderr, "%s thread'i oluşturulamadı\n", cfg.threadler[i].ad);
            yarida_kapat(cfg.tampon_sayisi, i, &dedektor);  /* Başlayanları durdur */
            return 1;
        }
    }

    /* 4) Config'teki süre kadar bekle (ana thread uyur, işçiler çalışır) */
    ms_uyu(cfg.calisma_suresi_sn * 1000);
    double sure_ms = gecen_ms();            /* Verim ölçümü için: t dolduğu an */
    dedektor_son_tarama();                  /* Son anlardaki tampon kilitlenmesini yakala */
    log_yaz("=== Süre doldu (%d sn), program durduruluyor ===", cfg.calisma_suresi_sn);

    /* 5) Kapanış: önce herkese "kapanıyoruz" de, sonra tamponları kapatıp
     *    zillerde uyuyanları uyandır, en son herkesin bitmesini bekle */
    kapanisi_baslat();
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        tampon_kapat(&tamponlar[i]);
    }
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        pthread_join(thread_idleri[i], NULL);   /* join: thread bitene kadar bekle */
    }
    pthread_join(dedektor, NULL);

    /* Bloke süreleri thread'ler tamamen durana kadar işlediği için, bloke
     * ve CPU yüzdeleri tüm thread'ler bittikten sonraki toplam süreye göre
     * hesaplanır. Böylece bir thread'in bloke yüzdesi %100'ü aşamaz. CPU
     * yüzdesi ise tek çekirdeğe göre verildiğinden, birden fazla çekirdek
     * kullanıldığında %100'ü aşabilir (örn. %150 = 1,5 çekirdek). */
    double toplam_ms = gecen_ms();
    double cpu_ms    = cpu_suresi_ms();     /* Kullanılan CPU süresi */

    /* 6) Performans raporu, ardından kaynakları serbest bırak */
    performans_raporu_yazdir(&cfg, tamponlar, isciler, sure_ms, toplam_ms, cpu_ms);
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        tampon_yok_et(&tamponlar[i]);
    }
    zaman_bitir();
    return 0;
}
