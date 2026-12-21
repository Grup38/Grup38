#ifndef METRIK_H
#define METRIK_H

#include "config.h"
#include "buffer.h"
#include "isci.h"

void performans_raporu_yazdir(const Yapilandirma *cfg, const Tampon *tamponlar,
                              const IsciBilgi *isciler, double sure_ms, double cpu_ms);

#endif
