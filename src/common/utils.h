/*
 * utils.h - Ortak yardımcı fonksiyonlar (loglama ve zamanlama)
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 */
#ifndef UTILS_H
#define UTILS_H

/* Programın başlangıç zamanını kaydeder. main() içinde en başta çağrılır. */
void zaman_baslat(void);

/* Program başladığından beri geçen süreyi milisaniye olarak döndürür. */
double gecen_ms(void);

/* Verilen milisaniye kadar çağıran thread'i uyutur. */
void ms_uyu(int ms);

/*
 * Ekrana zaman damgalı bir log satırı yazar. printf gibi kullanılır:
 *   log_yaz("%s, %s tamponuna %d koydu", ad, tampon, deger);
 * Birden fazla thread aynı anda çağırsa bile satırlar karışmaz.
 */
void log_yaz(const char *bicim, ...);

#endif /* UTILS_H */
