/*
 * buffer.h - Sınırlı tampon (bounded buffer) modülünün arayüzü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Tampon, üreticilerle tüketiciler arasındaki ortak bekleme yeridir
 * (pastane örneğindeki vitrin). Sabit kapasiteli dairesel bir dizi
 * olarak gerçekleştirilmiştir ve bir mutex ile korunur.
 */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include "config.h"     /* MAKS_AD sabiti için */

typedef struct {
    char ad[MAKS_AD];         /* Tamponun adı, örn. "A"                      */
    int *dizi;                /* Öğelerin tutulduğu dizi (raf)               */
    int  kapasite;            /* Rafın kaç öğe alabileceği                   */
    int  bas;                 /* Sıradaki ALINACAK öğenin yeri              */
    int  son;                 /* Sıradaki öğenin KONULACAĞI boş yer          */
    int  sayi;                /* Şu an tamponda kaç öğe var                  */
    int  kapali;              /* 1 ise program bitiyor, kimse beklemesin     */

    pthread_mutex_t kilit;      /* Vitrinin anahtarı (karşılıklı dışlama)    */
    pthread_cond_t  yer_acildi; /* Zil: tamponda yer açıldı (üreticiler için) */
    pthread_cond_t  oge_geldi;  /* Zil: tampona öğe geldi (tüketiciler için) */
} Tampon;

/* Tamponu hazırlar: diziyi ayırır, kilidi ve zilleri başlatır.
 * Başarılıysa 0, hata varsa -1 döndürür. */
int tampon_baslat(Tampon *t, const char *ad, int kapasite);

/* Tamponun kullandığı belleği ve senkronizasyon nesnelerini serbest bırakır. */
void tampon_yok_et(Tampon *t);

/* Tampona bir öğe ekler. Tampon doluysa yer açılana kadar bekler.
 * Başarılıysa 0, tampon kapatıldıysa -1 döndürür. */
int tampon_ekle(Tampon *t, int deger);

/* Tampondan bir öğe çıkarır ve *deger içine yazar. Tampon boşsa
 * öğe gelene kadar bekler. Başarılıysa 0, tampon kapatıldıysa -1 döndürür. */
int tampon_cikar(Tampon *t, int *deger);

/* Tamponu kapatır ve bekleyen herkesi uyandırır (program sonunda). */
void tampon_kapat(Tampon *t);

/* Dolu / boş kontrolleri (kilit alarak güvenli biçimde okur). */
int tampon_dolu_mu(Tampon *t);
int tampon_bos_mu(Tampon *t);

#endif /* BUFFER_H */