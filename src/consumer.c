/*
 * consumer.c - Tüketici (consumer) iş parçacığı
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Tüketici, program çalıştığı sürece:
 *   1) girdi tamponundan bir öğe alır (tampon boşsa bekler),
 *   2) hesaplama yapıyormuş gibi config'teki süre kadar uyur,
 *   3) config'te bir çıktı tamponu varsa (örn. B>C3>A) öğeyi oraya koyar.
 *
 * Kilitlenme modunda (config'te deadlock:1) aktaran tüketiciler 2. ve 3.
 * adımı tek seferde, İKİ KİLİDİ İÇ İÇE alarak yapar (tampon_aktar).
 */
#include <stddef.h>
#include "isci.h"
#include "kilit.h"
#include "utils.h"

/* Normal mod: önce al, işle, sonra (varsa) diğer tampona koy.
 * Aynı anda yalnızca BİR kilit tutulur, bu yüzden kilitlenme olamaz. */
static void normal_dongu(IsciBilgi *bilgi)
{
    const char *ad = bilgi->ayar->ad;

    while (!kapaniyor_mu()) {
        int deger;
        if (tampon_cikar(bilgi->girdi, &deger, bilgi->id) != 0) {
            break;                          /* Program kapanıyor */
        }
        bilgi->islem_sayisi++;
        if (ayrintili_log()) {
            log_yaz("%s, %s tamponundan %d aldı", ad, bilgi->girdi->ad, deger);
        }

        ms_uyu(bilgi->ayar->aralik_ms);     /* Hesaplamayı simüle et */

        /* Hem tüketen hem üreten thread ise sonucu çıktı tamponuna koy */
        if (bilgi->cikti != NULL) {
            if (tampon_ekle(bilgi->cikti, deger, bilgi->id) != 0) {
                break;
            }
            if (ayrintili_log()) {
                log_yaz("%s, %d değerini %s tamponuna aktardı", ad, deger, bilgi->cikti->ad);
            }
        }
    }
}

/* Kilitlenme modu: girdi kilidini tutarken çıktı kilidini de ister.
 * Ters sırada kilit alan başka bir aktarıcı varsa DEADLOCK oluşabilir. */
static void ic_ice_kilit_dongusu(IsciBilgi *bilgi)
{
    const char *ad = bilgi->ayar->ad;

    while (!kapaniyor_mu()) {
        int deger;
        int sonuc = tampon_aktar(bilgi->girdi, bilgi->cikti, bilgi->id,
                                 bilgi->ayar->aralik_ms, &deger);
        if (sonuc == -1) {
            break;                          /* Program kapanıyor */
        }
        if (sonuc == -2) {
            /* Dedektör bizi kurban seçti: kilitleri bıraktık, biraz bekleyip
             * diğer thread'in işini bitirmesine izin veriyoruz. */
            bilgi->kurban_sayisi++;
            if (ayrintili_log()) {
                log_yaz("%s kurban seçildiği için kilitlerini bıraktı, %d ms sonra tekrar deneyecek",
                        ad, bilgi->ayar->aralik_ms * 3);
            }
            ms_uyu(bilgi->ayar->aralik_ms * 3);
            continue;
        }
        if (sonuc == 1) {
            bilgi->islem_sayisi++;
            if (ayrintili_log()) {
                log_yaz("%s, %d değerini %s tamponundan %s tamponuna aktardı",
                        ad, deger, bilgi->girdi->ad, bilgi->cikti->ad);
            }
        } else {
            ms_uyu(bilgi->ayar->aralik_ms); /* Aktarılacak öğe yoktu */
        }
    }
}

void *tuketici_calis(void *arg)
{
    IsciBilgi *bilgi = (IsciBilgi *)arg;
    const char *ad   = bilgi->ayar->ad;

    if (bilgi->cikti != NULL) {
        log_yaz("%s başladı (tüketici, %s tamponundan alıp %s tamponuna aktaracak, her %d ms%s)",
                ad, bilgi->girdi->ad, bilgi->cikti->ad, bilgi->ayar->aralik_ms,
                bilgi->ic_ice_kilit ? ", İÇ İÇE KİLİT" : "");
    } else {
        log_yaz("%s başladı (tüketici, %s tamponundan her %d ms'de alacak)",
                ad, bilgi->girdi->ad, bilgi->ayar->aralik_ms);
    }

    if (bilgi->ic_ice_kilit && bilgi->cikti != NULL) {
        ic_ice_kilit_dongusu(bilgi);
    } else {
        normal_dongu(bilgi);
    }

    thread_bitti(bilgi->id);
    log_yaz("%s durdu (toplam %ld öğe tüketti)", ad, bilgi->islem_sayisi);
    return NULL;
}
