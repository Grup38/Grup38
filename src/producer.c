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
        /* Üretilen sayı: thread no * 100000 + sıra. Örn. P1 -> 100001, 100002...
         * Böylece logda bir sayıyı kimin ürettiği anlaşılır. */
        int deger = bilgi->no * 100000 + (++sayac);

        if (tampon_ekle(bilgi->cikti, deger, bilgi->id) != 0) {
            break;                          /* Program kapanıyor */
        }
        bilgi->islem_sayisi++;
        if (ayrintili_log()) {
            log_yaz("%s, %s tamponuna %d koydu", ad, bilgi->cikti->ad, deger);
        }

        ms_uyu(bilgi->ayar->aralik_ms);     /* Bir sonraki üretime kadar bekle */
    }

    thread_bitti(bilgi->id);
    log_yaz("%s durdu (toplam %ld öğe üretti)", ad, bilgi->islem_sayisi);
    return NULL;
}
