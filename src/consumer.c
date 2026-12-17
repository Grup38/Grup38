/*
 * consumer.c - Tüketici (consumer) iş parçacığı
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Tüketici, program çalıştığı sürece:
 *   1) girdi tamponundan bir öğe alır (tampon boşsa bekler),
 *   2) hesaplama yapıyormuş gibi config'teki süre kadar uyur,
 *   3) config'te bir çıktı tamponu varsa (örn. B>C3>A) öğeyi oraya koyar.
 * Tampon kapatıldığında (süre dolunca) döngüden çıkar.
 */
#include <stddef.h>
#include "isci.h"
#include "utils.h"

void *tuketici_calis(void *arg)
{
    IsciBilgi *bilgi = (IsciBilgi *)arg;
    const char *ad   = bilgi->ayar->ad;

    if (bilgi->cikti != NULL) {
        log_yaz("%s başladı (tüketici, %s tamponundan alıp %s tamponuna aktaracak, her %d ms)",
                ad, bilgi->girdi->ad, bilgi->cikti->ad, bilgi->ayar->aralik_ms);
    } else {
        log_yaz("%s başladı (tüketici, %s tamponundan her %d ms'de alacak)",
                ad, bilgi->girdi->ad, bilgi->ayar->aralik_ms);
    }

    while (1) {
        int deger;
        if (tampon_cikar(bilgi->girdi, &deger) != 0) {
            break;                          /* Tampon kapandı: süre doldu */
        }
        bilgi->islem_sayisi++;
        log_yaz("%s, %s tamponundan %d aldı", ad, bilgi->girdi->ad, deger);

        ms_uyu(bilgi->ayar->aralik_ms);     /* Hesaplamayı simüle et */

        /* Hem tüketen hem üreten thread ise sonucu çıktı tamponuna koy */
        if (bilgi->cikti != NULL) {
            if (tampon_ekle(bilgi->cikti, deger) != 0) {
                break;
            }
            log_yaz("%s, %d değerini %s tamponuna aktardı", ad, deger, bilgi->cikti->ad);
        }
    }

    log_yaz("%s durdu (toplam %ld öğe tüketti)", ad, bilgi->islem_sayisi);
    return NULL;
}