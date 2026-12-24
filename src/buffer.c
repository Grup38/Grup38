/*
 * buffer.c - Sınırlı tampon (bounded buffer) modülü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Senkronizasyon yaklaşımı:
 *   - Her tamponun kendi izlenen kilidi vardır. Tampona dokunan her kod
 *     önce bu kilidi alır, işi bitince bırakır (kritik bölge).
 *   - Tampon doluysa üretici, 'yer_acildi' koşul değişkeninde uyur.
 *   - Tampon boşsa tüketici, 'oge_geldi' koşul değişkeninde uyur.
 *   - kosul_bekle (pthread_cond_wait) uyurken kilidi otomatik bırakır,
 *     uyanınca geri alır.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "buffer.h"
#include "utils.h"

int tampon_baslat(Tampon *t, const char *ad, int kapasite)
{
    memset(t, 0, sizeof(*t));
    strncpy(t->ad, ad, MAKS_AD - 1);

    /* Raf için bellek ayır: kapasite kadar öğe */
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

    /* Kilidi ve iki zili (koşul değişkenlerini) başlat */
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

/* Kilit tutulurken çağrılır: rafın sonuna bir öğe koyar. */
static void rafa_koy(Tampon *t, int deger)
{
    t->dizi[t->son].deger = deger;
    t->dizi[t->son].eklenme_ms = gecen_ms();    /* Konulduğu anı kaydet */
    t->son = (t->son + 1) % t->kapasite;        /* Sona gelince başa dön */
    t->sayi++;
    t->eklenen++;
    pthread_cond_signal(&t->oge_geldi);         /* "Öğe geldi" zilini çal */
}

/* Kilit tutulurken çağrılır: rafın başından bir öğe alır. */
static int raftan_al(Tampon *t)
{
    int deger = t->dizi[t->bas].deger;

    /* Öğenin tamponda ne kadar beklediğini hesapla (ortalama bekleme için) */
    double bekleme = gecen_ms() - t->dizi[t->bas].eklenme_ms;
    t->toplam_bekleme_ms += bekleme;
    if (bekleme > t->en_uzun_bekleme_ms) {
        t->en_uzun_bekleme_ms = bekleme;
    }
    t->cikarilan++;

    t->bas = (t->bas + 1) % t->kapasite;        /* Sona gelince başa dön */
    t->sayi--;
    pthread_cond_signal(&t->yer_acildi);        /* "Yer açıldı" zilini çal */
    return deger;
}

int tampon_ekle(Tampon *t, int deger, int id)
{
    if (kilit_al(&t->kilit, id) != 0) {         /* Anahtarı al */
        return -1;
    }

    /* Tampon doluysa yer açılana kadar uyu. 'while': uyanınca tekrar
     * kontrol et, çünkü boşalan yeri başka bir üretici kapmış olabilir. */
    char neden[40];
    snprintf(neden, sizeof(neden), "%s tamponu dolu", t->ad);
    while (t->sayi == t->kapasite && !t->kapali) {
        kosul_bekle(&t->yer_acildi, &t->kilit, id, 1, neden);
    }

    if (t->kapali) {                            /* Program bitiyor */
        kilit_birak(&t->kilit, id);
        return -1;
    }

    rafa_koy(t, deger);                         /* Kritik bölge */

    /* Olay logu kilit bırakılmadan yazılır: böylece log sırası, tampona
     * erişimin gerçek sırasıyla aynı olur (kritik bölgenin içinde). */
    if (id >= 0 && ayrintili_log()) {
        log_yaz("%s, %s tamponuna %d koydu (tamponda %d/%d)",
                thread_adi(id), t->ad, deger, t->sayi, t->kapasite);
    }
    kilit_birak(&t->kilit, id);                 /* Anahtarı bırak */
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

    *deger = raftan_al(t);                      /* Kritik bölge */

    if (id >= 0 && ayrintili_log()) {           /* Log kritik bölgenin içinde */
        log_yaz("%s, %s tamponundan %d aldı (tamponda %d/%d)",
                thread_adi(id), t->ad, *deger, t->sayi, t->kapasite);
    }
    kilit_birak(&t->kilit, id);
    return 0;
}

int tampon_aktar(Tampon *kaynak, Tampon *hedef, int id, int isleme_ms, int *deger)
{
    /* 1) Kaynak tamponun kilidini al */
    int sonuc = kilit_al(&kaynak->kilit, id);
    if (sonuc != 0) {
        return sonuc;
    }

    /* 2) Kilidi tutarken işlem yapıyormuş gibi bekle. Bu bekleme, diğer
     *    thread'in de kendi ilk kilidini almasına fırsat verir. */
    ms_uyu(isleme_ms);

    /* 3) Kaynak kilidi ELİMİZDEYKEN hedef tamponun kilidini almaya çalış */
    sonuc = kilit_al(&hedef->kilit, id);
    if (sonuc != 0) {
        /* Kapanış veya kurban: elimizdeki kilidi de bırakıp geri çekil */
        kilit_birak(&kaynak->kilit, id);
        return sonuc;
    }

    /* 4) İki kilit de bizde: öğe varsa ve hedefte yer varsa taşı */
    int aktarildi = 0;
    if (kaynak->kapali || hedef->kapali) {
        aktarildi = -1;
    } else if (kaynak->sayi > 0 && hedef->sayi < hedef->kapasite) {
        *deger = raftan_al(kaynak);
        rafa_koy(hedef, *deger);
        aktarildi = 1;
        if (ayrintili_log()) {                  /* Log iki kilit de elimizdeyken */
            log_yaz("%s, %d değerini %s tamponundan %s tamponuna aktardı",
                    thread_adi(id), *deger, kaynak->ad, hedef->ad);
        }
    }

    /* 5) Kilitleri alış sırasının tersiyle bırak */
    kilit_birak(&hedef->kilit, id);
    kilit_birak(&kaynak->kilit, id);
    return aktarildi;
}

void tampon_kapat(Tampon *t)
{
    kilit_al(&t->kilit, -1);                    /* Ana thread (-1) */
    t->kapali = 1;
    /* broadcast: bu zilde uyuyan HERKESİ uyandırır (signal sadece birini) */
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
