#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "buffer.h"
#include "utils.h"

int tampon_baslat(Tampon *t, const char *ad, int kapasite)
{
    memset(t, 0, sizeof(*t));
    strncpy(t->ad, ad, MAKS_AD - 1);

    t->dizi = malloc(sizeof(Oge) * kapasite);
    if (t->dizi == NULL) {
        fprintf(stderr, "Bellek ayrılamadı: %s tamponu\n", ad);
        return -1;
    }
    t->kapasite = kapasite;
    t->bas = 0;
    t->son = 0;
    t->sayi = 0;
    t->kapali = 0;

    kilit_olustur(&t->kilit, ad);
    pthread_cond_init(&t->yer_acildi, NULL);
    pthread_cond_init(&t->oge_geldi, NULL);
    return 0;
}

void tampon_yok_et(Tampon *t)
{
    kilit_yok_et(&t->kilit);
    pthread_cond_destroy(&t->yer_acildi);
    pthread_cond_destroy(&t->oge_geldi);
    free(t->dizi);
    t->dizi = NULL;
}

static void rafa_koy(Tampon *t, int deger)
{
    t->dizi[t->son].deger = deger;
    t->dizi[t->son].eklenme_ms = gecen_ms();
    t->son = (t->son + 1) % t->kapasite;
    t->sayi++;
    t->eklenen++;
    pthread_cond_signal(&t->oge_geldi);
}

static int raftan_al(Tampon *t)
{
    int deger = t->dizi[t->bas].deger;

    double bekleme = gecen_ms() - t->dizi[t->bas].eklenme_ms;
    t->toplam_bekleme_ms += bekleme;
    if (bekleme > t->en_uzun_bekleme_ms) {
        t->en_uzun_bekleme_ms = bekleme;
    }
    t->cikarilan++;

    t->bas = (t->bas + 1) % t->kapasite;
    t->sayi--;
    pthread_cond_signal(&t->yer_acildi);
    return deger;
}

int tampon_ekle(Tampon *t, int deger, int id)
{
    if (kilit_al(&t->kilit, id) != 0) {
        return -1;
    }

    char neden[40];
    snprintf(neden, sizeof(neden), "%s tamponu dolu", t->ad);
    while (t->sayi == t->kapasite && !t->kapali) {
        kosul_bekle(&t->yer_acildi, &t->kilit, id, 1, neden);
    }

    if (t->kapali) {
        kilit_birak(&t->kilit, id);
        return -1;
    }

    rafa_koy(t, deger);
    kilit_birak(&t->kilit, id);
    return 0;
}

int tampon_cikar(Tampon *t, int *deger, int id)
{
    if (kilit_al(&t->kilit, id) != 0) {
        return -1;
    }

    char neden[40];
    snprintf(neden, sizeof(neden), "%s tamponu boş", t->ad);
    while (t->sayi == 0 && !t->kapali) {
        kosul_bekle(&t->oge_geldi, &t->kilit, id, 0, neden);
    }

    if (t->kapali) {
        kilit_birak(&t->kilit, id);
        return -1;
    }

    *deger = raftan_al(t);
    kilit_birak(&t->kilit, id);
    return 0;
}

int tampon_aktar(Tampon *kaynak, Tampon *hedef, int id, int isleme_ms, int *deger)
{
    int sonuc = kilit_al(&kaynak->kilit, id);
    if (sonuc != 0) {
        return sonuc;
    }

    // diger thread'in de ilk kilidini alabilmesi icin islem suresi kadar bekle
    ms_uyu(isleme_ms);

    sonuc = kilit_al(&hedef->kilit, id);
    if (sonuc != 0) {
        kilit_birak(&kaynak->kilit, id);
        return sonuc;
    }

    int aktarildi = 0;
    if (kaynak->kapali || hedef->kapali) {
        aktarildi = -1;
    } else if (kaynak->sayi > 0 && hedef->sayi < hedef->kapasite) {
        *deger = raftan_al(kaynak);
        rafa_koy(hedef, *deger);
        aktarildi = 1;
    }

    kilit_birak(&hedef->kilit, id);
    kilit_birak(&kaynak->kilit, id);
    return aktarildi;
}

void tampon_kapat(Tampon *t)
{
    kilit_al(&t->kilit, -1);
    t->kapali = 1;
    pthread_cond_broadcast(&t->yer_acildi);
    pthread_cond_broadcast(&t->oge_geldi);
    kilit_birak(&t->kilit, -1);
}

int tampon_dolu_mu(Tampon *t, int id)
{
    if (kilit_al(&t->kilit, id) != 0) {
        return -1;
    }
    int dolu = (t->sayi == t->kapasite);
    kilit_birak(&t->kilit, id);
    return dolu;
}

int tampon_bos_mu(Tampon *t, int id)
{
    if (kilit_al(&t->kilit, id) != 0) {
        return -1;
    }
    int bos = (t->sayi == 0);
    kilit_birak(&t->kilit, id);
    return bos;
}
