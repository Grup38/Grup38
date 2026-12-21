#ifndef UTILS_H
#define UTILS_H

void zaman_baslat(void);
double gecen_ms(void);
void ms_uyu(int ms);
void kapanis_bildir(void);
int kapanis_bildirildi_mi(void);
void log_yaz(const char *bicim, ...);
void ayrintili_log_ayarla(int acik);
int ayrintili_log(void);
double cpu_suresi_ms(void);

#endif
