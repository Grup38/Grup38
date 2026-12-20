/*
 * config.h - Yapılandırma (config) dosyası ayrıştırıcısının arayüzü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Bu dosya, config dosyasından okunan bilgilerin bellekte hangi
 * veri yapılarında (struct) tutulacağını ve ayrıştırıcı
 * fonksiyonlarının bildirimlerini içerir.
 */
#ifndef CONFIG_H
#define CONFIG_H

/* Sabit üst sınırlar: diziler bu boyutlarda ayrılır */
#define MAKS_TAMPON   16   /* En fazla kaç paylaşılan tampon olabilir   */
#define MAKS_THREAD   64   /* En fazla kaç iş parçacığı olabilir        */
#define MAKS_AD       16   /* Tampon / thread adlarının en uzun hali    */

/* Sayısal değerlerin kabul edilen aralıkları (taşmayı önlemek için) */
#define MAKS_KAPASITE 1000000   /* Bir tamponun en büyük kapasitesi       */
#define MAKS_SURE_SN  86400     /* En uzun çalışma süresi: 24 saat        */
#define MAKS_ARALIK_MS 3600000  /* En uzun thread aralığı: 1 saat         */

/* İş parçacığının türü */
typedef enum {
    THREAD_BELIRSIZ = 0,   /* Henüz bağlantı satırı okunmadı             */
    THREAD_URETICI,        /* Üretici: P1>A gibi                          */
    THREAD_TUKETICI        /* Tüketici: A>C1 veya B>C3>A gibi             */
} ThreadTuru;

/* Bir paylaşılan tamponun ayarları (örn. A[22]) */
typedef struct {
    char ad[MAKS_AD];      /* Tamponun adı, örn. "A"                     */
    int  kapasite;         /* Tamponun alabileceği en fazla öğe sayısı   */
} TamponAyar;

/* Bir iş parçacığının ayarları */
typedef struct {
    char       ad[MAKS_AD];    /* Thread adı, örn. "P1", "C3"              */
    ThreadTuru tur;            /* Üretici mi, tüketici mi                  */
    int        girdi_tampon;   /* Okuduğu tamponun indisi, yoksa -1        */
    int        cikti_tampon;   /* Yazdığı tamponun indisi, yoksa -1        */
    int        aralik_ms;      /* Her işlem arasında beklenecek süre (ms)  */
} ThreadAyar;

/* Config dosyasının tamamı */
typedef struct {
    TamponAyar tamponlar[MAKS_TAMPON];
    int        tampon_sayisi;
    ThreadAyar threadler[MAKS_THREAD];
    int        thread_sayisi;
    int        calisma_suresi_sn;   /* t:20 satırındaki değer (saniye) */
    int        kilitlenme_modu;     /* deadlock:1 satırı varsa 1: aktaran
                                       tüketiciler iki kilidi iç içe alır  */
} Yapilandirma;

/*
 * Config dosyasını okur ve 'cfg' yapısını doldurur.
 * Başarılıysa 0, hata varsa -1 döndürür (hata mesajı ekrana yazılır).
 */
int config_oku(const char *dosya_yolu, Yapilandirma *cfg);

/* Okunan yapılandırmayı okunabilir bir özet olarak ekrana yazar. */
void config_yazdir(const Yapilandirma *cfg);

/* Adı verilen tamponun indisini döndürür, bulunamazsa -1. */
int tampon_bul(const Yapilandirma *cfg, const char *ad);

#endif /* CONFIG_H */
