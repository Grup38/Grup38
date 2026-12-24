/*
 * producer.c - Üretici (producer) iş parçacığı
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Üretici, program çalıştığı sürece:
 *   1) bir tamsayı üretir,
 *   2) bu sayıyı çıktı tamponuna koyar (tampon doluysa bekler),
 *   3) config'te verilen süre kadar uyur.
 * Program kapanırken (süre dolunca) döngüden çıkar.
 */
#include "isci.h"
#include "kilit.h"
#include "utils.h"

void *uretici_calis(void *arg)
{
    IsciBilgi *bilgi = (IsciBilgi *)arg;   /* void* -> asıl türüne çevir */
    const char *ad   = bilgi->ayar->ad;
    int sayac = 0;

    log_yaz("%s başladı (üretici, %s tamponuna her %d ms'de yazacak)",
            ad, bilgi->cikti->ad, bilgi->ayar->aralik_ms);

    while (!kapaniyor_mu()) {
        /* Üretilen sayı: thread no * 1000000 + sıra. Örn. P1 -> 1000001, 1000002...
         * Böylece logda bir sayıyı kimin ürettiği anlaşılır. Bir üretici
         * 999.999 öğeyi aşarsa sayaç başa döner (çakışma olmasın diye). */
        sayac = (sayac % 999999) + 1;
        int deger = bilgi->no * 1000000 + sayac;

        if (tampon_ekle(bilgi->cikti, deger, bilgi->id) != 0) {
            break;                          /* Program kapanıyor */
        }
        bilgi->islem_sayisi++;                  /* "koydu" logu tampon modülünde */

        ms_uyu(bilgi->ayar->aralik_ms);     /* Bir sonraki üretime kadar bekle */
    }

    thread_bitti(bilgi->id);
    log_yaz("%s durdu (toplam %ld öğe üretti)", ad, bilgi->islem_sayisi);
    return NULL;
}
