#include <stdio.h>
#include <pthread.h>
#include "config.h"
#include "buffer.h"
#include "isci.h"
#include "kilit.h"
#include "deadlock.h"
#include "metrik.h"
#include "utils.h"

static Yapilandirma cfg;
static Tampon tamponlar[MAKS_TAMPON];
static IsciBilgi isciler[MAKS_THREAD];
static pthread_t thread_idleri[MAKS_THREAD];

int main(int argc, char *argv[])
{
    const char *config_yolu = NULL;
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] == 'q' && argv[i][2] == '\0') {
            ayrintili_log_ayarla(0);
        } else {
            config_yolu = argv[i];
        }
    }
    if (config_yolu == NULL) {
        fprintf(stderr, "Kullanım: %s [-q] <config_dosyasi>\n", argv[0]);
        return 1;
    }

    if (config_oku(config_yolu, &cfg) != 0) {
        fprintf(stderr, "Config dosyası okunamadı, program sonlandırılıyor.\n");
        return 1;
    }
    config_yazdir(&cfg);
    zaman_baslat();

    izleme_baslat(&cfg);
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        if (tampon_baslat(&tamponlar[i], cfg.tamponlar[i].ad, cfg.tamponlar[i].kapasite) != 0) {
            return 1;
        }
    }

    pthread_t dedektor;
    if (pthread_create(&dedektor, NULL, dedektor_calis, NULL) != 0) {
        fprintf(stderr, "Dedektör thread'i oluşturulamadı\n");
        return 1;
    }

    for (int i = 0; i < cfg.thread_sayisi; i++) {
        const ThreadAyar *ayar = &cfg.threadler[i];
        IsciBilgi *bilgi = &isciler[i];

        bilgi->ayar = ayar;
        bilgi->no = i + 1;
        bilgi->id = i;
        bilgi->ic_ice_kilit = cfg.kilitlenme_modu;
        bilgi->girdi = (ayar->girdi_tampon >= 0) ? &tamponlar[ayar->girdi_tampon] : NULL;
        bilgi->cikti = (ayar->cikti_tampon >= 0) ? &tamponlar[ayar->cikti_tampon] : NULL;
        bilgi->islem_sayisi = 0;
        bilgi->kurban_sayisi = 0;

        izleme_rol_ayarla(i,
                          bilgi->girdi ? &bilgi->girdi->kilit : NULL,
                          bilgi->cikti ? &bilgi->cikti->kilit : NULL);

        void *(*fonksiyon)(void *) =
            (ayar->tur == THREAD_URETICI) ? uretici_calis : tuketici_calis;

        if (pthread_create(&thread_idleri[i], NULL, fonksiyon, bilgi) != 0) {
            fprintf(stderr, "%s thread'i oluşturulamadı\n", ayar->ad);
            return 1;
        }
    }

    ms_uyu(cfg.calisma_suresi_sn * 1000);
    double sure_ms = gecen_ms();
    log_yaz("=== Süre doldu (%d sn), program durduruluyor ===", cfg.calisma_suresi_sn);

    dedektor_son_tarama();

    kapanisi_baslat();
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        tampon_kapat(&tamponlar[i]);
    }
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        pthread_join(thread_idleri[i], NULL);
    }
    pthread_join(dedektor, NULL);

    double cpu_ms = cpu_suresi_ms();

    performans_raporu_yazdir(&cfg, tamponlar, isciler, sure_ms, cpu_ms);
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        tampon_yok_et(&tamponlar[i]);
    }
    return 0;
}
