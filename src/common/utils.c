/*
 * utils.c - Ortak yardımcı fonksiyonlar (loglama ve zamanlama)
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 */
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <pthread.h>
#include <sys/resource.h>
#include "utils.h"

/* Programın başladığı an (gecen_ms bu ana göre hesaplanır) */
static struct timespec baslangic;

/* Log kilidi: aynı anda yalnızca bir thread ekrana yazabilsin.
 * PTHREAD_MUTEX_INITIALIZER ile kilit, init çağrısı olmadan hazır olur. */
static pthread_mutex_t log_kilidi = PTHREAD_MUTEX_INITIALIZER;

/* Ayrıntılı log bayrağı (program başında bir kez ayarlanır, sonra sadece okunur) */
static int ayrintili = 1;

void zaman_baslat(void)
{
    /* CLOCK_MONOTONIC: bilgisayar saati değiştirilse bile geri gitmeyen saat */
    clock_gettime(CLOCK_MONOTONIC, &baslangic);
}

double gecen_ms(void)
{
    struct timespec simdi;
    clock_gettime(CLOCK_MONOTONIC, &simdi);
    return (simdi.tv_sec - baslangic.tv_sec) * 1000.0 +
           (simdi.tv_nsec - baslangic.tv_nsec) / 1000000.0;
}

void ms_uyu(int ms)
{
    /* nanosleep saniye + nanosaniye ister: 2500 ms -> 2 sn + 500.000.000 ns */
    struct timespec sure;
    sure.tv_sec  = ms / 1000;
    sure.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&sure, NULL);
}

void log_yaz(const char *bicim, ...)
{
    va_list argumanlar;                 /* "..." ile gelen değişken sayıda argüman */

    pthread_mutex_lock(&log_kilidi);    /* Log anahtarını al */

    printf("[%9.3f ms] ", gecen_ms());  /* Zaman damgası */
    va_start(argumanlar, bicim);
    vprintf(bicim, argumanlar);         /* printf'in "..." alan versiyonu */
    va_end(argumanlar);
    printf("\n");
    fflush(stdout);                     /* Satırı hemen ekrana bas */

    pthread_mutex_unlock(&log_kilidi);  /* Log anahtarını bırak */
}

void ayrintili_log_ayarla(int acik)
{
    ayrintili = acik;
}

int ayrintili_log(void)
{
    return ayrintili;
}

double cpu_suresi_ms(void)
{
    /* getrusage: işletim sisteminden bu sürecin kaynak kullanımını ister */
    struct rusage kullanim;
    getrusage(RUSAGE_SELF, &kullanim);
    double kullanici = kullanim.ru_utime.tv_sec * 1000.0 + kullanim.ru_utime.tv_usec / 1000.0;
    double sistem    = kullanim.ru_stime.tv_sec * 1000.0 + kullanim.ru_stime.tv_usec / 1000.0;
    return kullanici + sistem;
}
