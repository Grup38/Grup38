#include "isci.h"
#include "kilit.h"
#include "utils.h"

void *uretici_calis(void *arg)
{
    IsciBilgi *bilgi = (IsciBilgi *)arg;
    const char *ad = bilgi->ayar->ad;
    int sayac = 0;

    log_yaz("%s başladı (üretici, %s tamponuna her %d ms'de yazacak)",
            ad, bilgi->cikti->ad, bilgi->ayar->aralik_ms);

    while (!kapaniyor_mu()) {
        int deger = bilgi->no * 100000 + (++sayac);

        if (tampon_ekle(bilgi->cikti, deger, bilgi->id) != 0) {
            break;
        }
        bilgi->islem_sayisi++;
        if (ayrintili_log()) {
            log_yaz("%s, %s tamponuna %d koydu", ad, bilgi->cikti->ad, deger);
        }

        ms_uyu(bilgi->ayar->aralik_ms);
    }

    thread_bitti(bilgi->id);
    log_yaz("%s durdu (toplam %ld öğe üretti)", ad, bilgi->islem_sayisi);
    return NULL;
}
