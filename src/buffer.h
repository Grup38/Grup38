/*
 * buffer.h - Sınırlı tampon (bounded buffer) modülünün arayüzü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Tampon, üreticilerle tüketiciler arasındaki ortak bekleme yeridir
 * (pastane örneğindeki vitrin). Sabit kapasiteli dairesel bir dizi
 * olarak gerçekleştirilmiştir ve bir İZLENEN kilit (kilit.h) ile korunur.
 *
 * Fonksiyonlardaki 'id' parametresi, çağıran thread'in kimliğidir
 * (loglarda ve kilitlenme tespitinde kullanılır; ana thread için -1).
 */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include "config.h"
#include "kilit.h"

/* Tampondaki bir öğe: değeri ve tampona konulduğu an (bekleme süresi için) */
typedef struct {
    int    deger;
    double eklenme_ms;
} Oge;

typedef struct {
    char ad[MAKS_AD];         /* Tamponun adı, örn. "A"                      */
    Oge *dizi;                /* Öğelerin tutulduğu dizi (raf)               */
    int  kapasite;            /* Rafın kaç öğe alabileceği                   */
    int  bas;                 /* Sıradaki ALINACAK öğenin yeri              */
    int  son;                 /* Sıradaki öğenin KONULACAĞI boş yer          */
    int  sayi;                /* Şu an tamponda kaç öğe var                  */
    int  kapali;              /* 1 ise program bitiyor, kimse beklemesin     */

    /* Performans ölçümleri (kilit tutulurken güncellenir) */
    long   eklenen;           /* Toplam eklenen öğe sayısı                   */
    long   cikarilan;         /* Toplam çıkarılan öğe sayısı                 */
    double toplam_bekleme_ms; /* Çıkarılan öğelerin tamponda bekleme toplamı  */
    double en_uzun_bekleme_ms;/* Bir öğenin tamponda beklediği en uzun süre  */

    IzlenenKilit    kilit;      /* Vitrinin anahtarı (izlenen mutex)          */
    pthread_cond_t  yer_acildi; /* Zil: tamponda yer açıldı (üreticiler için) */
    pthread_cond_t  oge_geldi;  /* Zil: tampona öğe geldi (tüketiciler için) */
} Tampon;

/* Tamponu hazırlar. Başarılıysa 0, hata varsa -1 döndürür. */
int tampon_baslat(Tampon *t, const char *ad, int kapasite);

/* Tamponun kullandığı belleği ve senkronizasyon nesnelerini serbest bırakır. */
void tampon_yok_et(Tampon *t);

/* Tampona bir öğe ekler; doluysa yer açılana kadar bekler.
 * Başarılıysa 0, program kapanıyorsa -1 döndürür. */
int tampon_ekle(Tampon *t, int deger, int id);

/* Tampondan bir öğe çıkarır; boşsa öğe gelene kadar bekler.
 * Başarılıysa 0, program kapanıyorsa -1 döndürür. */
int tampon_cikar(Tampon *t, int *deger, int id);

/*
 * İÇ İÇE KİLİTLİ AKTARIM (kilitlenme deneyi için):
 * Önce kaynak tamponun kilidini alır, 'isleme_ms' kadar bekler, sonra
 * hedef tamponun kilidini alır ve bir öğeyi kaynaktan hedefe taşır.
 * İki kilidi AYNI ANDA tuttuğu için, başka bir thread aynı kilitleri
 * ters sırada alırsa kilitlenme (deadlock) oluşabilir.
 * Dönüş:  1 -> öğe aktarıldı
 *         0 -> aktarılacak öğe veya boş yer yoktu
 *        -1 -> program kapanıyor
 *        -2 -> dedektör bu thread'i kurban seçti (tüm kilitler bırakıldı)
 */
int tampon_aktar(Tampon *kaynak, Tampon *hedef, int id, int isleme_ms, int *deger);

/* Tamponu kapatır ve bekleyen herkesi uyandırır (program sonunda). */
void tampon_kapat(Tampon *t);

/* Dolu / boş kontrolleri (kilit alarak güvenli biçimde okur).
 * 1: evet, 0: hayır, -1: program kapanıyor. */
int tampon_dolu_mu(Tampon *t, int id);
int tampon_bos_mu(Tampon *t, int id);

#endif /* BUFFER_H */
