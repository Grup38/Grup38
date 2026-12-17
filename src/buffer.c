/*
 * buffer.c - Sınırlı tampon (bounded buffer) modülü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Senkronizasyon yaklaşımı:
 *   - Her tamponun kendi mutex'i (kilit) vardır. Tampona dokunan her kod
 *     önce bu kilidi alır, işi bitince bırakır (kritik bölge).
 *   - Tampon doluysa üretici, 'yer_acildi' koşul değişkeninde uyur.
 *   - Tampon boşsa tüketici, 'oge_geldi' koşul değişkeninde uyur.
 *   - pthread_cond_wait uyurken kilidi otomatik bırakır, uyanınca geri alır.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "buffer.h"

int tampon_baslat(Tampon *t, const char *ad, int kapasite)
{
    memset(t, 0, sizeof(*t));
    strncpy(t->ad, ad, MAKS_AD - 1);

    /* Raf için bellek ayır: kapasite kadar int */
    t->dizi = malloc(sizeof(int) * kapasite);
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
    pthread_mutex_init(&t->kilit, NULL);
    pthread_cond_init(&t->yer_acildi, NULL);
    pthread_cond_init(&t->oge_geldi, NULL);
    return 0;
}

void tampon_yok_et(Tampon *t)
{
    pthread_mutex_destroy(&t->kilit);
    pthread_cond_destroy(&t->yer_acildi);
    pthread_cond_destroy(&t->oge_geldi);
    free(t->dizi);
    t->dizi = NULL;
}

int tampon_ekle(Tampon *t, int deger)
{
    pthread_mutex_lock(&t->kilit);              /* Anahtarı al */

    /* Tampon doluysa yer açılana kadar uyu.
     * 'if' değil 'while' kullanıyoruz: uyanınca durumu TEKRAR kontrol
     * etmeliyiz, çünkü başka bir üretici boşalan yeri bizden önce
     * doldurmuş olabilir. */
    while (t->sayi == t->kapasite && !t->kapali) {
        pthread_cond_wait(&t->yer_acildi, &t->kilit);
    }

    if (t->kapali) {                            /* Program bitiyor */
        pthread_mutex_unlock(&t->kilit);
        return -1;
    }

    /* ---- Kritik bölge: öğeyi rafa koy ---- */
    t->dizi[t->son] = deger;
    t->son = (t->son + 1) % t->kapasite;        /* Sona gelince başa dön */
    t->sayi++;
    /* -------------------------------------- */

    pthread_cond_signal(&t->oge_geldi);         /* "Öğe geldi" zilini çal */
    pthread_mutex_unlock(&t->kilit);            /* Anahtarı bırak */
    return 0;
}

int tampon_cikar(Tampon *t, int *deger)
{
    pthread_mutex_lock(&t->kilit);              /* Anahtarı al */

    /* Tampon boşsa öğe gelene kadar uyu */
    while (t->sayi == 0 && !t->kapali) {
        pthread_cond_wait(&t->oge_geldi, &t->kilit);
    }

    if (t->kapali) {                            /* Program bitiyor */
        pthread_mutex_unlock(&t->kilit);
        return -1;
    }

    /* ---- Kritik bölge: öğeyi raftan al ---- */
    *deger = t->dizi[t->bas];
    t->bas = (t->bas + 1) % t->kapasite;        /* Sona gelince başa dön */
    t->sayi--;
    /* --------------------------------------- */

    pthread_cond_signal(&t->yer_acildi);        /* "Yer açıldı" zilini çal */
    pthread_mutex_unlock(&t->kilit);            /* Anahtarı bırak */
    return 0;
}

void tampon_kapat(Tampon *t)
{
    pthread_mutex_lock(&t->kilit);
    t->kapali = 1;
    /* broadcast: bu zilde uyuyan HERKESİ uyandırır (signal sadece birini) */
    pthread_cond_broadcast(&t->yer_acildi);
    pthread_cond_broadcast(&t->oge_geldi);
    pthread_mutex_unlock(&t->kilit);
}

int tampon_dolu_mu(Tampon *t)
{
    pthread_mutex_lock(&t->kilit);
    int dolu = (t->sayi == t->kapasite);
    pthread_mutex_unlock(&t->kilit);
    return dolu;
}

int tampon_bos_mu(Tampon *t)
{
    pthread_mutex_lock(&t->kilit);
    int bos = (t->sayi == 0);
    pthread_mutex_unlock(&t->kilit);
    return bos;
}