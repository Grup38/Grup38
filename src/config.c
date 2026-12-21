#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <errno.h>
#include "config.h"

#define SATIR_UZUNLUGU 256

static void yorumu_sil(char *satir)
{
    char *yorum = strstr(satir, "//");
    if (yorum != NULL) {
        *yorum = '\0';
    }
    yorum = strchr(satir, '#');
    if (yorum != NULL) {
        *yorum = '\0';
    }
}

static char *kirp(char *metin)
{
    while (isspace((unsigned char)*metin)) {
        metin++;
    }
    char *son = metin + strlen(metin);
    while (son > metin && isspace((unsigned char)son[-1])) {
        son--;
    }
    *son = '\0';
    return metin;
}

static int ad_gecerli_mi(const char *ad)
{
    size_t uzunluk = strlen(ad);
    if (uzunluk == 0 || uzunluk >= MAKS_AD) {
        return 0;
    }
    for (size_t i = 0; i < uzunluk; i++) {
        if (!isalnum((unsigned char)ad[i]) && ad[i] != '_') {
            return 0;
        }
    }
    return 1;
}

int tampon_bul(const Yapilandirma *cfg, const char *ad)
{
    for (int i = 0; i < cfg->tampon_sayisi; i++) {
        if (strcmp(cfg->tamponlar[i].ad, ad) == 0) {
            return i;
        }
    }
    return -1;
}

static ThreadAyar *thread_bul_veya_ekle(Yapilandirma *cfg, const char *ad)
{
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        if (strcmp(cfg->threadler[i].ad, ad) == 0) {
            return &cfg->threadler[i];
        }
    }
    if (cfg->thread_sayisi >= MAKS_THREAD) {
        return NULL;
    }
    ThreadAyar *yeni = &cfg->threadler[cfg->thread_sayisi++];
    memset(yeni, 0, sizeof(*yeni));
    strcpy(yeni->ad, ad);
    yeni->tur = THREAD_BELIRSIZ;
    yeni->girdi_tampon = -1;
    yeni->cikti_tampon = -1;
    yeni->aralik_ms = 0;
    return yeni;
}

static int tam_sayi_oku(const char *metin, long en_kucuk, long en_buyuk, int *deger)
{
    char *son;
    errno = 0;
    long sayi = strtol(metin, &son, 10);

    if (son == metin || errno == ERANGE) {
        return -1;
    }
    while (isspace((unsigned char)*son)) {
        son++;
    }
    if (*son != '\0' || sayi < en_kucuk || sayi > en_buyuk) {
        return -1;
    }
    *deger = (int)sayi;
    return 0;
}

static int tampon_satiri(Yapilandirma *cfg, char *satir, int satir_no)
{
    char *ac = strchr(satir, '[');
    char *kapa = strchr(satir, ']');
    if (kapa == NULL || kapa < ac || kirp(kapa + 1)[0] != '\0') {
        fprintf(stderr, "Config hatası (satır %d): tampon satırı 'A[22]' biçiminde olmalı: %s\n",
                satir_no, satir);
        return -1;
    }
    *ac = '\0';
    *kapa = '\0';
    char *temiz_ad = kirp(satir);
    int kapasite;

    if (!ad_gecerli_mi(temiz_ad) ||
        tam_sayi_oku(ac + 1, 1, MAKS_KAPASITE, &kapasite) != 0) {
        fprintf(stderr, "Config hatası (satır %d): geçersiz tampon adı veya kapasite "
                        "(kapasite 1-%d arasında olmalı)\n", satir_no, MAKS_KAPASITE);
        return -1;
    }
    if (tampon_bul(cfg, temiz_ad) >= 0) {
        fprintf(stderr, "Config hatası (satır %d): '%s' tamponu iki kez tanımlanmış\n",
                satir_no, temiz_ad);
        return -1;
    }
    if (cfg->tampon_sayisi >= MAKS_TAMPON) {
        fprintf(stderr, "Config hatası (satır %d): en fazla %d tampon tanımlanabilir\n",
                satir_no, MAKS_TAMPON);
        return -1;
    }
    TamponAyar *t = &cfg->tamponlar[cfg->tampon_sayisi++];
    strcpy(t->ad, temiz_ad);
    t->kapasite = kapasite;
    return 0;
}

static int baglanti_satiri(Yapilandirma *cfg, char *satir, int satir_no)
{
    char *parca[3];
    int parca_sayisi = 0;

    // strtok bos parcalari atladigi icin '>' uzerinden elle boluyoruz
    char *bas = satir;
    while (1) {
        char *ok = strchr(bas, '>');
        if (ok != NULL) {
            *ok = '\0';
        }
        if (parca_sayisi == 3) {
            fprintf(stderr, "Config hatası (satır %d): bir satırda en fazla iki '>' olabilir\n",
                    satir_no);
            return -1;
        }
        parca[parca_sayisi] = kirp(bas);
        if (parca[parca_sayisi][0] == '\0') {
            fprintf(stderr, "Config hatası (satır %d): '>' işaretlerinin arasında ad eksik\n",
                    satir_no);
            return -1;
        }
        parca_sayisi++;
        if (ok == NULL) {
            break;
        }
        bas = ok + 1;
    }
    if (parca_sayisi < 2) {
        fprintf(stderr, "Config hatası (satır %d): eksik bağlantı satırı\n", satir_no);
        return -1;
    }

    const char *thread_adi;
    int girdi = -1, cikti = -1;
    ThreadTuru tur;

    if (parca_sayisi == 3) {
        girdi = tampon_bul(cfg, parca[0]);
        thread_adi = parca[1];
        cikti = tampon_bul(cfg, parca[2]);
        tur = THREAD_TUKETICI;
        if (girdi < 0 || cikti < 0) {
            fprintf(stderr, "Config hatası (satır %d): '%s' veya '%s' tamponu tanımlı değil\n",
                    satir_no, parca[0], parca[2]);
            return -1;
        }
    } else if (tampon_bul(cfg, parca[0]) >= 0) {
        girdi = tampon_bul(cfg, parca[0]);
        thread_adi = parca[1];
        tur = THREAD_TUKETICI;
    } else {
        thread_adi = parca[0];
        cikti = tampon_bul(cfg, parca[1]);
        tur = THREAD_URETICI;
        if (cikti < 0) {
            fprintf(stderr, "Config hatası (satır %d): '%s' tamponu tanımlı değil "
                            "(tamponlar bağlantılardan önce yazılmalı)\n",
                    satir_no, parca[1]);
            return -1;
        }
    }

    if (!ad_gecerli_mi(thread_adi)) {
        fprintf(stderr, "Config hatası (satır %d): geçersiz thread adı '%s'\n",
                satir_no, thread_adi);
        return -1;
    }
    ThreadAyar *th = thread_bul_veya_ekle(cfg, thread_adi);
    if (th == NULL) {
        fprintf(stderr, "Config hatası (satır %d): en fazla %d thread tanımlanabilir\n",
                satir_no, MAKS_THREAD);
        return -1;
    }
    if (th->tur != THREAD_BELIRSIZ) {
        fprintf(stderr, "Config hatası (satır %d): '%s' için bağlantı iki kez tanımlanmış\n",
                satir_no, thread_adi);
        return -1;
    }
    th->tur = tur;
    th->girdi_tampon = girdi;
    th->cikti_tampon = cikti;
    return 0;
}

static int zamanlama_satiri(Yapilandirma *cfg, char *satir, int satir_no)
{
    char *iki_nokta = strchr(satir, ':');
    *iki_nokta = '\0';
    char *ad = kirp(satir);
    int aralik;

    if (!ad_gecerli_mi(ad) || tam_sayi_oku(iki_nokta + 1, 1, MAKS_ARALIK_MS, &aralik) != 0) {
        fprintf(stderr, "Config hatası (satır %d): zamanlama satırı 'P1:2' biçiminde, "
                        "1-%d ms arasında tam sayı olmalı\n", satir_no, MAKS_ARALIK_MS);
        return -1;
    }
    ThreadAyar *th = thread_bul_veya_ekle(cfg, ad);
    if (th == NULL) {
        fprintf(stderr, "Config hatası (satır %d): en fazla %d thread tanımlanabilir\n",
                satir_no, MAKS_THREAD);
        return -1;
    }
    th->aralik_ms = aralik;
    return 0;
}

static int dogrula(const Yapilandirma *cfg)
{
    int hata = 0;

    if (cfg->tampon_sayisi == 0) {
        fprintf(stderr, "Config hatası: hiç tampon tanımlanmamış\n");
        hata = 1;
    }
    if (cfg->thread_sayisi < 3) {
        fprintf(stderr, "Config hatası: en az 3 thread tanımlanmalı (şu an %d)\n",
                cfg->thread_sayisi);
        hata = 1;
    }
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        const ThreadAyar *th = &cfg->threadler[i];
        if (th->tur == THREAD_BELIRSIZ) {
            fprintf(stderr, "Config hatası: '%s' için bağlantı satırı yok (örn. %s>A)\n",
                    th->ad, th->ad);
            hata = 1;
        }
        if (th->aralik_ms <= 0) {
            fprintf(stderr, "Config hatası: '%s' için zamanlama satırı yok (örn. %s:10)\n",
                    th->ad, th->ad);
            hata = 1;
        }
    }

    int uretici = 0, tuketici = 0;
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        if (cfg->threadler[i].tur == THREAD_URETICI) {
            uretici++;
        } else if (cfg->threadler[i].tur == THREAD_TUKETICI) {
            tuketici++;
        }
    }
    if (uretici == 0 || tuketici == 0) {
        fprintf(stderr, "Config hatası: en az bir üretici ve bir tüketici olmalı "
                        "(üretici: %d, tüketici: %d)\n", uretici, tuketici);
        hata = 1;
    }

    // okunan her tampona yazan en az bir thread olmali
    for (int b = 0; b < cfg->tampon_sayisi; b++) {
        int okuyan = 0, yazan = 0;
        for (int i = 0; i < cfg->thread_sayisi; i++) {
            okuyan += (cfg->threadler[i].girdi_tampon == b);
            yazan += (cfg->threadler[i].cikti_tampon == b);
        }
        if (okuyan > 0 && yazan == 0) {
            fprintf(stderr, "Config hatası: '%s' tamponundan okuyan var ama yazan yok\n",
                    cfg->tamponlar[b].ad);
            hata = 1;
        }
    }
    return hata ? -1 : 0;
}

int config_oku(const char *dosya_yolu, Yapilandirma *cfg)
{
    FILE *dosya = fopen(dosya_yolu, "r");
    if (dosya == NULL) {
        perror(dosya_yolu);
        return -1;
    }

    memset(cfg, 0, sizeof(*cfg));
    cfg->calisma_suresi_sn = -1;

    char satir_tamponu[SATIR_UZUNLUGU];
    int satir_no = 0;
    int sonuc = 0;

    while (sonuc == 0 && fgets(satir_tamponu, sizeof(satir_tamponu), dosya) != NULL) {
        satir_no++;
        yorumu_sil(satir_tamponu);
        char *satir = kirp(satir_tamponu);

        if (satir[0] == '\0') {
            continue;
        }

        if (strchr(satir, '[') != NULL) {
            sonuc = tampon_satiri(cfg, satir, satir_no);
        } else if (strchr(satir, '>') != NULL) {
            sonuc = baglanti_satiri(cfg, satir, satir_no);
        } else if (strncmp(satir, "deadlock:", 9) == 0) {
            if (tam_sayi_oku(satir + 9, 0, 1, &cfg->kilitlenme_modu) != 0) {
                fprintf(stderr, "Config hatası (satır %d): 'deadlock:1' veya 'deadlock:0' olmalı\n",
                        satir_no);
                sonuc = -1;
            }
        } else if (satir[0] == 't' && satir[1] == ':') {
            if (tam_sayi_oku(satir + 2, 1, MAKS_SURE_SN, &cfg->calisma_suresi_sn) != 0) {
                fprintf(stderr, "Config hatası (satır %d): 't:20' biçiminde, 1-%d sn arasında "
                                "tam sayı olmalı\n", satir_no, MAKS_SURE_SN);
                sonuc = -1;
            }
        } else if (strchr(satir, ':') != NULL) {
            sonuc = zamanlama_satiri(cfg, satir, satir_no);
        } else {
            fprintf(stderr, "Config hatası (satır %d): satır anlaşılamadı: %s\n",
                    satir_no, satir);
            sonuc = -1;
        }
    }
    fclose(dosya);

    if (sonuc != 0) {
        return -1;
    }

    if (cfg->calisma_suresi_sn < 0) {
        fprintf(stderr, "Uyarı: 't:' satırı yok, çalışma süresi 60 sn kabul edildi\n");
        cfg->calisma_suresi_sn = 60;
    }

    return dogrula(cfg);
}

void config_yazdir(const Yapilandirma *cfg)
{
    printf("=========== YAPILANDIRMA ===========\n");
    printf("Çalışma süresi : %d sn\n", cfg->calisma_suresi_sn);
    printf("Kilitlenme modu: %s\n", cfg->kilitlenme_modu ? "AÇIK (iç içe kilit)" : "kapalı");

    printf("Tamponlar (%d):\n", cfg->tampon_sayisi);
    for (int i = 0; i < cfg->tampon_sayisi; i++) {
        printf("  %-4s kapasite = %d\n", cfg->tamponlar[i].ad, cfg->tamponlar[i].kapasite);
    }

    printf("İş parçacıkları (%d):\n", cfg->thread_sayisi);
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        const ThreadAyar *th = &cfg->threadler[i];
        const char *girdi = (th->girdi_tampon >= 0) ? cfg->tamponlar[th->girdi_tampon].ad : "-";
        const char *cikti = (th->cikti_tampon >= 0) ? cfg->tamponlar[th->cikti_tampon].ad : "-";
        printf("  %-4s %s  okur: %-3s yazar: %-3s her %d ms\n",
               th->ad,
               th->tur == THREAD_URETICI ? "üretici " : "tüketici",
               girdi, cikti, th->aralik_ms);
    }
    printf("====================================\n");
}
