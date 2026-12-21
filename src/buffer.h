#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include "config.h"
#include "kilit.h"

typedef struct {
    int deger;
    double eklenme_ms;
} Oge;

typedef struct {
    char ad[MAKS_AD];
    Oge *dizi;
    int kapasite;
    int bas;
    int son;
    int sayi;
    int kapali;

    long eklenen;
    long cikarilan;
    double toplam_bekleme_ms;
    double en_uzun_bekleme_ms;

    IzlenenKilit kilit;
    pthread_cond_t yer_acildi;
    pthread_cond_t oge_geldi;
} Tampon;

int tampon_baslat(Tampon *t, const char *ad, int kapasite);
void tampon_yok_et(Tampon *t);
int tampon_ekle(Tampon *t, int deger, int id);
int tampon_cikar(Tampon *t, int *deger, int id);

// deadlock:1 modunda iki kilidi ic ice alarak aktarim yapar
int tampon_aktar(Tampon *kaynak, Tampon *hedef, int id, int isleme_ms, int *deger);

void tampon_kapat(Tampon *t);
int tampon_dolu_mu(Tampon *t, int id);
int tampon_bos_mu(Tampon *t, int id);

#endif
