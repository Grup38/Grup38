/*
 * utils.h - Ortak yardımcı fonksiyonlar (loglama ve zamanlama)
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 */
#ifndef UTILS_H
#define UTILS_H

/* Programın başlangıç zamanını kaydeder. main() içinde en başta çağrılır. */
void zaman_baslat(void);

/* zaman_baslat'ın hazırladığı kaynakları serbest bırakır (program sonunda). */
void zaman_bitir(void);

/* Program başladığından beri geçen süreyi milisaniye olarak döndürür. */
double gecen_ms(void);

/*
 * Verilen milisaniye kadar çağıran thread'i uyutur.
 * Kapanış bildirilirse (kapanis_bildir) uyku hemen yarıda kesilir;
 * böylece uzun aralıklı thread'ler program sonunda beklemeden çıkar.
 */
void ms_uyu(int ms);

/* Programın kapandığını bildirir ve uyuyan tüm thread'leri uyandırır. */
void kapanis_bildir(void);

/* Kapanış bildirildi mi? (1: evet, 0: hayır) */
int kapanis_bildirildi_mi(void);

/*
 * Ekrana zaman damgalı bir log satırı yazar. printf gibi kullanılır:
 *   log_yaz("%s, %s tamponuna %d koydu", ad, tampon, deger);
 * Birden fazla thread aynı anda çağırsa bile satırlar karışmaz.
 */
void log_yaz(const char *bicim, ...);

/*
 * Ayrıntılı log (üretme/tüketme/kilit olayları) açık mı?
 * -q seçeneğiyle kapatılır; kilitlenme raporları ve özet her zaman yazılır.
 */
void ayrintili_log_ayarla(int acik);
int  ayrintili_log(void);

/* Programın şimdiye kadar kullandığı toplam CPU süresi (ms):
 * kullanıcı modu + çekirdek (sistem) modu, tüm thread'ler dahil. */
double cpu_suresi_ms(void);

#endif /* UTILS_H */
