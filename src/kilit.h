/*
 * kilit.h - İzlenen kilit (mutex) ve thread kayıt sistemi
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * pthread_mutex_lock/unlock doğrudan çağrılmaz; bunun yerine bu modüldeki
 * kilit_al / kilit_birak fonksiyonları kullanılır. Bu fonksiyonlar:
 *   1) her kilit alma / bırakma / bekleme olayını loglar,
 *   2) "hangi kilit kimde, hangi thread neyi bekliyor" bilgisini
 *      ortak bir kayıt tablosuna yazar.
 * Kilitlenme dedektörü (deadlock.c) bu tabloya bakarak çalışır.
 */
#ifndef KILIT_H
#define KILIT_H

#include <pthread.h>
#include "config.h"

/* Bir thread'in o anki durumu */
typedef enum {
    DURUM_CALISIYOR = 0,     /* Çalışıyor veya uyuyor (sleep), bloke değil   */
    DURUM_KILIT_BEKLIYOR,    /* Bir mutex'in serbest kalmasını bekliyor       */
    DURUM_KOSUL_BEKLIYOR,    /* Tampon dolu/boş olduğu için zilde uyuyor      */
    DURUM_BITTI              /* Thread sonlandı                               */
} ThreadDurumu;

/* İzlenen kilit: normal bir mutex + kimde olduğu bilgisi + sayaçlar */
typedef struct {
    pthread_mutex_t mutex;          /* Asıl kilit                                */
    char ad[MAKS_AD];               /* Kilidin adı (tamponun adı), örn. "A"      */
    int  sahip;                     /* Kilidi tutan thread'in id'si, boşsa -1    */
    long alinma_sayisi;             /* Toplam kaç kez alındı                     */
    long cekisme_sayisi;            /* Alınırken kaç kez beklemek gerekti        */
    long vazgecme_sayisi;           /* Beklerken kaç kez ALINMADAN vazgeçildi
                                       (kurban seçilme veya kapanış)            */
} IzlenenKilit;

/* Kayıt tablosundaki bir thread satırı */
typedef struct {
    char          ad[MAKS_AD];          /* "P1", "C3" ...                        */
    ThreadDurumu  durum;
    IzlenenKilit *bekledigi_kilit;      /* DURUM_KILIT_BEKLIYOR iken dolu        */
    char          bekleme_nedeni[40];   /* DURUM_KOSUL_BEKLIYOR iken: "A dolu"   */
    double        bekleme_basi_ms;      /* Beklemeye başladığı an                */
    double        toplam_bloke_ms;      /* Toplam bekleyerek geçirdiği süre      */
    int           kurban;               /* Dedektör bu thread'i kurban seçti mi  */
    int           kurban_secilme;       /* Şimdiye kadar kaç kez kurban seçildi  */

    /* Tampon kaynaklı kilitlenmeyi tespit etmek için gereken bilgiler */
    IzlenenKilit *kosul_kilidi;         /* KOSUL_BEKLIYOR iken: hangi tampon     */
    int           yer_bekliyor;         /* 1: tamponda YER bekliyor (dolu),
                                           0: tamponda ÖĞE bekliyor (boş)        */
    IzlenenKilit *girdi_kilidi;         /* Okuduğu tamponun kilidi (yoksa NULL)  */
    IzlenenKilit *cikti_kilidi;         /* Yazdığı tamponun kilidi (yoksa NULL)  */
} ThreadKaydi;

/* Ortak kayıt tablosu ve onu koruyan kilit (dedektör de kullanır) */
extern pthread_mutex_t izleme_kilidi;
extern ThreadKaydi     thread_kayitlari[MAKS_THREAD];
extern int             kayitli_thread_sayisi;
extern IzlenenKilit   *kilit_listesi[MAKS_TAMPON];
extern int             kayitli_kilit_sayisi;

/* Config'teki thread adlarını kayıt tablosuna yazar. Thread'ler başlamadan çağrılır. */
void izleme_baslat(const Yapilandirma *cfg);

/* Thread'in hangi tampondan okuyup hangisine yazdığını kayda geçirir.
 * Dedektör, "bu tamponu kim boşaltabilir / kim doldurabilir" sorusunu
 * bu bilgiyle cevaplar. */
void izleme_rol_ayarla(int id, IzlenenKilit *girdi_kilidi, IzlenenKilit *cikti_kilidi);

/* İzlenen kilidi hazırlar / yok eder. */
void kilit_olustur(IzlenenKilit *k, const char *ad);
void kilit_yok_et(IzlenenKilit *k);

/*
 * Kilidi alır. id: çağıran thread'in id'si (ana thread için -1).
 * Dönüş:  0  -> kilit alındı
 *        -1  -> program kapanıyor, kilit ALINMADI
 *        -2  -> dedektör bu thread'i kurban seçti, kilit ALINMADI
 */
int kilit_al(IzlenenKilit *k, int id);

/* Kilidi bırakır. */
void kilit_birak(IzlenenKilit *k, int id);

/*
 * Kilidi bırakıp verilen koşul değişkeninde (zilde) uyur; uyanınca kilidi
 * geri alır (pthread_cond_wait).
 * yer_bekliyor: 1 ise tampon dolu olduğu için yer, 0 ise boş olduğu için öğe
 * bekleniyor. 'neden' kayıt tablosuna ve loga yazılan açıklamadır.
 */
void kosul_bekle(pthread_cond_t *kosul, IzlenenKilit *k, int id,
                 int yer_bekliyor, const char *neden);

/* Thread'in bittiğini kayıt tablosuna yazar. */
void thread_bitti(int id);

/* Program kapanışını başlatır / kapanış başladı mı sorar. */
void kapanisi_baslat(void);
int  kapaniyor_mu(void);

/* id'si verilen thread'in adını döndürür (-1 için "ANA"). */
const char *thread_adi(int id);

#endif /* KILIT_H */
