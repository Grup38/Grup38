/*
 * metrik.h - Performans ölçümlerinin hesaplanması ve raporlanması
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Ölçülen metrikler:
 *   - Verim (throughput)          : saniyede yapılan tüketim işlemi sayısı
 *                                   (ve sistemden çıkan öğe sayısı)
 *   - Ortalama bekleme süresi     : bir öğenin tamponda ortalama bekleme süresi
 *   - İş parçacığı bloke süreleri : her thread'in kilit/tampon bekleyerek
 *                                   geçirdiği toplam süre
 *   - Kilitlenme sıklığı          : tespit edilen kilitlenme sayısı / dakika
 *   - CPU kullanımı               : kullanılan CPU süresi / gerçek süre
 */
#ifndef METRIK_H
#define METRIK_H

#include "config.h"
#include "buffer.h"
#include "isci.h"

/*
 * Program sonunda (tüm thread'ler bittikten sonra) çağrılır.
 * sure_ms  : t süresinin dolduğu an (verim bu süreye göre hesaplanır)
 * toplam_ms: tüm thread'ler bittiği an (bloke ve CPU yüzdeleri buna göre)
 * cpu_ms   : kullanılan CPU süresi
 */
void performans_raporu_yazdir(const Yapilandirma *cfg, const Tampon *tamponlar,
                              const IsciBilgi *isciler, double sure_ms,
                              double toplam_ms, double cpu_ms);

#endif /* METRIK_H */
