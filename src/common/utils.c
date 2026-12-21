#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
#include <sys/resource.h>
#include "utils.h"

static struct timespec baslangic;
static pthread_mutex_t log_kilidi = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t uyku_kilidi = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t uyku_zili;
static int kapanis = 0;
static int ayrintili = 1;

void zaman_baslat(void)
{
    clock_gettime(CLOCK_MONOTONIC, &baslangic);

    pthread_condattr_t ozellik;
    pthread_condattr_init(&ozellik);
    pthread_condattr_setclock(&ozellik, CLOCK_MONOTONIC);
    pthread_cond_init(&uyku_zili, &ozellik);
    pthread_condattr_destroy(&ozellik);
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
    struct timespec son_an;
    clock_gettime(CLOCK_MONOTONIC, &son_an);
    son_an.tv_sec += ms / 1000;
    son_an.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (son_an.tv_nsec >= 1000000000L) {
        son_an.tv_sec++;
        son_an.tv_nsec -= 1000000000L;
    }

    pthread_mutex_lock(&uyku_kilidi);
    while (!kapanis) {
        if (pthread_cond_timedwait(&uyku_zili, &uyku_kilidi, &son_an) == ETIMEDOUT) {
            break;
        }
    }
    pthread_mutex_unlock(&uyku_kilidi);
}

void kapanis_bildir(void)
{
    pthread_mutex_lock(&uyku_kilidi);
    kapanis = 1;
    pthread_cond_broadcast(&uyku_zili);
    pthread_mutex_unlock(&uyku_kilidi);
}

int kapanis_bildirildi_mi(void)
{
    pthread_mutex_lock(&uyku_kilidi);
    int sonuc = kapanis;
    pthread_mutex_unlock(&uyku_kilidi);
    return sonuc;
}

void log_yaz(const char *bicim, ...)
{
    va_list argumanlar;

    pthread_mutex_lock(&log_kilidi);
    printf("[%9.3f ms] ", gecen_ms());
    va_start(argumanlar, bicim);
    vprintf(bicim, argumanlar);
    va_end(argumanlar);
    printf("\n");
    fflush(stdout);
    pthread_mutex_unlock(&log_kilidi);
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
    struct rusage kullanim;
    getrusage(RUSAGE_SELF, &kullanim);
    double kullanici = kullanim.ru_utime.tv_sec * 1000.0 + kullanim.ru_utime.tv_usec / 1000.0;
    double sistem = kullanim.ru_stime.tv_sec * 1000.0 + kullanim.ru_stime.tv_usec / 1000.0;
    return kullanici + sistem;
}
