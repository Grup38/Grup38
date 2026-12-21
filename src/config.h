#ifndef CONFIG_H
#define CONFIG_H

#define MAKS_TAMPON 16
#define MAKS_THREAD 64
#define MAKS_AD 16

#define MAKS_KAPASITE 1000000
#define MAKS_SURE_SN 86400
#define MAKS_ARALIK_MS 3600000

typedef enum {
    THREAD_BELIRSIZ = 0,
    THREAD_URETICI,
    THREAD_TUKETICI
} ThreadTuru;

typedef struct {
    char ad[MAKS_AD];
    int kapasite;
} TamponAyar;

typedef struct {
    char ad[MAKS_AD];
    ThreadTuru tur;
    int girdi_tampon;
    int cikti_tampon;
    int aralik_ms;
} ThreadAyar;

typedef struct {
    TamponAyar tamponlar[MAKS_TAMPON];
    int tampon_sayisi;
    ThreadAyar threadler[MAKS_THREAD];
    int thread_sayisi;
    int calisma_suresi_sn;
    int kilitlenme_modu; // deadlock:1 ayari varsa 1
} Yapilandirma;

int config_oku(const char *dosya_yolu, Yapilandirma *cfg);
void config_yazdir(const Yapilandirma *cfg);
int tampon_bul(const Yapilandirma *cfg, const char *ad);

#endif
