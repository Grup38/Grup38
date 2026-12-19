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
 * sure_ms: ölçülen çalışma süresi (t süresi dolduğu an), cpu_ms: kullanılan CPU süresi
 */
void performans_raporu_yazdir(const Yapilandirma *cfg, const Tampon *tamponlar,
                              const IsciBilgi *isciler, double sure_ms, double cpu_ms);

#endif /* METRIK_H */
