#ifndef ISCI_H
#define ISCI_H

#include "config.h"
#include "buffer.h"

typedef struct {
    const ThreadAyar *ayar;
    int no;
    int id;
    int ic_ice_kilit;
    Tampon *girdi;
    Tampon *cikti;
    long islem_sayisi;
    long kurban_sayisi;
} IsciBilgi;

void *uretici_calis(void *arg);
void *tuketici_calis(void *arg);

#endif
