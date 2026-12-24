/*
 * metrik.c - Performans ölçümlerinin hesaplanması ve raporlanması
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Bu fonksiyon thread'ler bittikten sonra çağrıldığı için ortak verilere
 * kilitsiz erişmek güvenlidir (artık kimse onları değiştirmiyor).
 */
#include <stdio.h>
#include "metrik.h"
#include "kilit.h"
#include "deadlock.h"

void performans_raporu_yazdir(const Yapilandirma *cfg, const Tampon *tamponlar,
                              const IsciBilgi *isciler, double sure_ms,
                              double toplam_ms, double cpu_ms)
{
    double sure_sn = sure_ms / 1000.0;

    /* ---- Üretim ve tüketim toplamları ---- */
    /* tuketilen: TÜM tüketim işlemleri (aktaran tüketicilerin işlemleri dahil;
     *            bir öğe zincirde birden fazla kez tüketilebilir)
     * nihai    : sistemden ÇIKAN öğeler (çıktı tamponu olmayan tüketiciler) */
    long uretilen = 0, tuketilen = 0, nihai = 0, yolda = 0;
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        if (isciler[i].ayar->tur == THREAD_URETICI) {
            uretilen += isciler[i].islem_sayisi;
        } else {
            tuketilen += isciler[i].islem_sayisi;
            yolda += isciler[i].yolda_kalan;
            if (isciler[i].cikti == NULL) {
                nihai += isciler[i].islem_sayisi;
            }
        }
    }
    long kalan = 0;
    for (int i = 0; i < cfg->tampon_sayisi; i++) {
        kalan += tamponlar[i].sayi;
    }

    printf("\n=============== PERFORMANS RAPORU ===============\n");
    printf("Çalışma süresi             : %.2f sn (kapanış dahil %.2f sn)\n",
           sure_sn, toplam_ms / 1000.0);
    printf("Toplam üretilen öğe        : %ld\n", uretilen);
    printf("Toplam tüketim işlemi      : %ld (aktarımlar dahil)\n", tuketilen);
    printf("Sistemden çıkan öğe        : %ld (nihai tüketim)\n", nihai);
    printf("VERİM (throughput)         : %.1f işlem/sn (toplam tüketim işlemi)\n",
           tuketilen / sure_sn);
    printf("Nihai verim                : %.1f öğe/sn (sistemden çıkan öğe)\n", nihai / sure_sn);
    printf("Üretim hızı                : %.1f öğe/sn\n", uretilen / sure_sn);

    /* ÖĞE DENGESİ: üretilen her öğe ya sistemden çıkmış, ya bir tamponda
     * kalmış, ya da kapanışta iki tampon arasında "yolda" kalmış olmalıdır.
     * Denge tutuyorsa hiçbir öğe kaybolmamış ve iki kez tüketilmemiştir. */
    printf("Tamponlarda kalan öğe      : %ld\n", kalan);
    printf("Kapanışta yolda kalan öğe  : %ld (alınmış, diğer tampona aktarılamamış)\n", yolda);
    printf("ÖĞE DENGESİ                : %ld üretilen = %ld çıkan + %ld kalan + %ld yolda -> %s\n",
           uretilen, nihai, kalan, yolda,
           (uretilen == nihai + kalan + yolda) ? "TUTARLI" : "TUTARSIZ");

    /* ---- Tampon bazında öğe bekleme süreleri ---- */
    printf("\nÖğelerin tamponda bekleme süreleri:\n");
    long toplam_cikarilan = 0;
    double toplam_bekleme = 0;
    for (int i = 0; i < cfg->tampon_sayisi; i++) {
        const Tampon *t = &tamponlar[i];
        double ortalama = (t->cikarilan > 0) ? t->toplam_bekleme_ms / t->cikarilan : 0;
        printf("  %-3s eklenen: %6ld  çıkarılan: %6ld  ort. bekleme: %8.2f ms  "
               "en uzun: %8.2f ms  kalan: %d/%d\n",
               t->ad, t->eklenen, t->cikarilan, ortalama, t->en_uzun_bekleme_ms,
               t->sayi, t->kapasite);
        toplam_cikarilan += t->cikarilan;
        toplam_bekleme += t->toplam_bekleme_ms;
    }
    printf("ORTALAMA BEKLEME SÜRESİ    : %.2f ms (tüm tamponlar)\n",
           toplam_cikarilan > 0 ? toplam_bekleme / toplam_cikarilan : 0.0);

    /* ---- İş parçacığı bloke olma süreleri ---- */
    printf("\nİş parçacığı bloke olma süreleri (kilit veya dolu/boş tampon beklerken):\n");
    double bloke_toplam = 0;
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        double bloke = thread_kayitlari[i].toplam_bloke_ms;
        bloke_toplam += bloke;
        printf("  %-4s %s işlem: %6ld  bloke: %9.1f ms (%%%5.1f)",
               isciler[i].ayar->ad,
               /* UTF-8 harfler hizayı bozmasın diye sabit uzunluklu metin */
               isciler[i].ayar->tur == THREAD_URETICI ? "üretici " : "tüketici",
               isciler[i].islem_sayisi, bloke, 100.0 * bloke / toplam_ms);
        if (isciler[i].kurban_sayisi > 0) {
            printf("  kurban: %ld", isciler[i].kurban_sayisi);
        }
        printf("\n");
    }
    printf("ORTALAMA BLOKE SÜRESİ      : %.1f ms (thread başına, %%%.1f)\n",
           bloke_toplam / cfg->thread_sayisi,
           100.0 * (bloke_toplam / cfg->thread_sayisi) / toplam_ms);

    /* ---- Kilit istatistikleri ---- */
    printf("\nKilit istatistikleri:\n");
    for (int i = 0; i < cfg->tampon_sayisi; i++) {
        const IzlenenKilit *k = &tamponlar[i].kilit;
        /* Toplam deneme = başarılı alımlar + beklerken vazgeçilenler. Oran bu
         * toplama göre hesaplanır, böylece %100'ü aşamaz. */
        long deneme = k->alinma_sayisi + k->vazgecme_sayisi;
        printf("  %-3s kilidi: %6ld kez alındı, %6ld kez çekişme (%%%.1f)",
               k->ad, k->alinma_sayisi, k->cekisme_sayisi,
               deneme > 0 ? 100.0 * k->cekisme_sayisi / deneme : 0.0);
        if (k->vazgecme_sayisi > 0) {
            printf(", %ld kez alınmadan vazgeçildi", k->vazgecme_sayisi);
        }
        printf("\n");
    }

    /* ---- Kilitlenme sıklığı ve CPU ---- */
    int kilitlenme = tespit_edilen_kilitlenme_sayisi();
    printf("\nKİLİTLENME SAYISI          : %d\n", kilitlenme);
    printf("KİLİTLENME SIKLIĞI         : %.1f / dakika\n", kilitlenme / (sure_sn / 60.0));
    printf("CPU süresi                 : %.1f ms\n", cpu_ms);
    printf("CPU KULLANIMI              : %%%.2f (bir çekirdeğin yüzdesi olarak)\n",
           100.0 * cpu_ms / toplam_ms);
    printf("=================================================\n");
}
