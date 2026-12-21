#ifndef KILIT_H
#define KILIT_H

#include <pthread.h>
#include "config.h"

typedef enum {
    DURUM_CALISIYOR = 0,
    DURUM_KILIT_BEKLIYOR,
    DURUM_KOSUL_BEKLIYOR,
    DURUM_BITTI
} ThreadDurumu;

typedef struct {
    pthread_mutex_t mutex;
    char ad[MAKS_AD];
    int sahip;
    long alinma_sayisi;
    long cekisme_sayisi;
} IzlenenKilit;

typedef struct {
    char ad[MAKS_AD];
    ThreadDurumu durum;
    IzlenenKilit *bekledigi_kilit;
    char bekleme_nedeni[40];
    double bekleme_basi_ms;
    double toplam_bloke_ms;
    int kurban;
    int kurban_secilme;

    IzlenenKilit *kosul_kilidi;
    int yer_bekliyor; // 1: yer bekliyor, 0: oge bekliyor
    IzlenenKilit *girdi_kilidi;
    IzlenenKilit *cikti_kilidi;
} ThreadKaydi;

extern pthread_mutex_t izleme_kilidi;
extern ThreadKaydi thread_kayitlari[MAKS_THREAD];
extern int kayitli_thread_sayisi;
extern IzlenenKilit *kilit_listesi[MAKS_TAMPON];
extern int kayitli_kilit_sayisi;

void izleme_baslat(const Yapilandirma *cfg);
void izleme_rol_ayarla(int id, IzlenenKilit *girdi_kilidi, IzlenenKilit *cikti_kilidi);

void kilit_olustur(IzlenenKilit *k, const char *ad);
void kilit_yok_et(IzlenenKilit *k);

// Donus: 0 alindi, -1 kapanis, -2 kurban secildi
int kilit_al(IzlenenKilit *k, int id);
void kilit_birak(IzlenenKilit *k, int id);

void kosul_bekle(pthread_cond_t *kosul, IzlenenKilit *k, int id,
                 int yer_bekliyor, const char *neden);
void thread_bitti(int id);

void kapanisi_baslat(void);
int kapaniyor_mu(void);
const char *thread_adi(int id);

#endif
