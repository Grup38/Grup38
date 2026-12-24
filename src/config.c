/*
 * config.c - Yapılandırma (config) dosyası ayrıştırıcısı
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Desteklenen satır biçimleri (// sonrası yorum kabul edilir):
 *   A[22]      -> A adında, 22 kapasiteli tampon
 *   t:20       -> program 20 saniye çalışır
 *   P1>A       -> P1 üreticisi A tamponuna yazar
 *   A>C1       -> C1 tüketicisi A tamponundan okur
 *   B>C3>A     -> C3, B'den okur, işleyip A'ya yazar
 *   P1:2       -> P1 her 2 ms'de bir çalışır
 *   deadlock:1 -> kilitlenme deneyi modu (aktaran tüketiciler, örn. A>C1>B,
 *                 iki tamponun kilidini aynı anda / iç içe alır)
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <errno.h>
#include "config.h"

#define SATIR_UZUNLUGU 1024   /* Bir satırın (yorum dahil) en fazla uzunluğu */

/* ---------------------------------------------------------------
 * Yardımcı fonksiyonlar (sadece bu dosyada kullanılır -> static)
 * --------------------------------------------------------------- */

/* Satırdaki "//" veya "#" ile başlayan yorumu siler. */
static void yorumu_sil(char *satir)
{
    char *yorum = strstr(satir, "//");
    if (yorum != NULL) {
        *yorum = '\0';          /* Yorumun başladığı yerde metni bitir */
    }
    yorum = strchr(satir, '#');
    if (yorum != NULL) {
        *yorum = '\0';
    }
}

/*
 * Metnin başındaki ve sonundaki boşlukları (boşluk, tab, \r, \n) siler.
 * Windows'ta yazılmış dosyalardaki '\r' karakteri de böylece temizlenir.
 * Kırpılmış metnin başlangıç adresini döndürür.
 */
static char *kirp(char *metin)
{
    while (isspace((unsigned char)*metin)) {
        metin++;                              /* Baştaki boşlukları atla */
    }
    char *son = metin + strlen(metin);
    while (son > metin && isspace((unsigned char)son[-1])) {
        son--;                                /* Sondaki boşlukları geri sar */
    }
    *son = '\0';
    return metin;
}

/* Bir adın geçerli olup olmadığını kontrol eder (harf, rakam, _). */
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

/*
 * Adı verilen thread'i bulur; yoksa listeye yeni bir thread ekler.
 * Böylece "P1:2" satırı "P1>A" satırından önce gelse bile sorun olmaz.
 * Yer kalmadıysa NULL döndürür.
 */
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
    yeni->aralik_ms = 0;            /* 0 = henüz zamanlama satırı okunmadı */
    return yeni;
}

/* ---------------------------------------------------------------
 * Satır türlerine göre ayrıştırıcılar
 * Her biri başarılıysa 0, hatalıysa -1 döndürür.
 * --------------------------------------------------------------- */

static int tam_sayi_oku(const char *metin, long en_kucuk, long en_buyuk, int *deger);

/* "A[22]" biçimindeki tampon satırı */
static int tampon_satiri(Yapilandirma *cfg, char *satir, int satir_no)
{
    /* Satırı '[' ve ']' karakterlerinden elle bölüyoruz: "A[22]" -> "A" ve "22".
     * ']' karakterinden SONRA başka bir şey kalmamalı (örn. "A[3]xyz" reddedilir). */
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
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        if (strcmp(cfg->threadler[i].ad, temiz_ad) == 0) {
            fprintf(stderr, "Config hatası (satır %d): '%s' hem tampon hem thread adı olamaz\n",
                    satir_no, temiz_ad);
            return -1;
        }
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

/*
 * Metindeki tam sayıyı okur ve [en_kucuk, en_buyuk] aralığında olup olmadığını
 * kontrol eder (örn. "t:20" satırındaki "20").
 * strtol kullanılır: çok büyük sayılarda taşmayı (ERANGE) bildirir, sscanf ise
 * bildirmez. Sayıdan sonra boşluk dışında karakter varsa (örn. "1abc") hata verir.
 * Başarılıysa 0, hatalıysa -1 döndürür.
 */
static int tam_sayi_oku(const char *metin, long en_kucuk, long en_buyuk, int *deger)
{
    char *son;
    errno = 0;
    long sayi = strtol(metin, &son, 10);

    if (son == metin || errno == ERANGE) {
        return -1;                          /* Sayı yok ya da sayı çok büyük */
    }
    while (isspace((unsigned char)*son)) {
        son++;
    }
    if (*son != '\0' || sayi < en_kucuk || sayi > en_buyuk) {
        return -1;                          /* Fazladan karakter ya da aralık dışı */
    }
    *deger = (int)sayi;
    return 0;
}

/* "P1>A", "A>C1" veya "B>C3>A" biçimindeki bağlantı satırı */
static int baglanti_satiri(Yapilandirma *cfg, char *satir, int satir_no)
{
    char *parca[3];
    int   parca_sayisi = 0;

    /* Metni '>' karakterlerinden elle bölüyoruz: "B>C3>A" -> "B","C3","A".
     * (strtok kullanmıyoruz, çünkü strtok "P1>>A" gibi boş parçaları sessizce
     * atlar ve hatalı satırı kabul ederdi.) */
    char *bas = satir;
    while (1) {
        char *ok = strchr(bas, '>');
        if (ok != NULL) {
            *ok = '\0';                         /* Parçayı burada bitir */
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
        /* B>C3>A : tüketici B'den okur, A'ya yazar */
        girdi      = tampon_bul(cfg, parca[0]);
        thread_adi = parca[1];
        cikti      = tampon_bul(cfg, parca[2]);
        tur        = THREAD_TUKETICI;
        if (girdi < 0 || cikti < 0) {
            fprintf(stderr, "Config hatası (satır %d): '%s' veya '%s' tamponu tanımlı değil\n",
                    satir_no, parca[0], parca[2]);
            return -1;
        }
        if (girdi == cikti) {
            /* A>C1>A: aynı tampona aktarım anlamsızdır; kilitlenme modunda aynı
             * kilidi iki kez almaya çalışıp kendi kendini kilitler. */
            fprintf(stderr, "Config hatası (satır %d): bir tüketici okuduğu tampona "
                            "geri yazamaz (%s>%s>%s)\n",
                    satir_no, parca[0], parca[1], parca[2]);
            return -1;
        }
    } else if (tampon_bul(cfg, parca[0]) >= 0) {
        /* Sol taraf bir tampon ise: A>C1 -> tüketici */
        girdi      = tampon_bul(cfg, parca[0]);
        thread_adi = parca[1];
        tur        = THREAD_TUKETICI;
    } else {
        /* Aksi halde: P1>A -> üretici */
        thread_adi = parca[0];
        cikti      = tampon_bul(cfg, parca[1]);
        tur        = THREAD_URETICI;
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
    if (tampon_bul(cfg, thread_adi) >= 0) {
        /* Aynı ad hem tampon hem thread olursa satırlar belirsizleşir */
        fprintf(stderr, "Config hatası (satır %d): '%s' hem tampon hem thread adı olamaz\n",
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
    th->tur          = tur;
    th->girdi_tampon = girdi;
    th->cikti_tampon = cikti;
    return 0;
}

/* "P1:2" biçimindeki zamanlama satırı */
static int zamanlama_satiri(Yapilandirma *cfg, char *satir, int satir_no)
{
    char *iki_nokta = strchr(satir, ':');
    *iki_nokta = '\0';                          /* "P1" ve "2" olarak ikiye böl */
    char *ad = kirp(satir);
    int aralik;

    if (!ad_gecerli_mi(ad) || tam_sayi_oku(iki_nokta + 1, 1, MAKS_ARALIK_MS, &aralik) != 0) {
        fprintf(stderr, "Config hatası (satır %d): zamanlama satırı 'P1:2' biçiminde, "
                        "1-%d ms arasında tam sayı olmalı\n", satir_no, MAKS_ARALIK_MS);
        return -1;
    }
    if (tampon_bul(cfg, ad) >= 0) {
        fprintf(stderr, "Config hatası (satır %d): '%s' bir tampon adı; zamanlama yalnızca "
                        "thread'lere verilir\n", satir_no, ad);
        return -1;
    }
    ThreadAyar *th = thread_bul_veya_ekle(cfg, ad);
    if (th == NULL) {
        fprintf(stderr, "Config hatası (satır %d): en fazla %d thread tanımlanabilir\n",
                satir_no, MAKS_THREAD);
        return -1;
    }
    if (th->aralik_ms > 0) {
        fprintf(stderr, "Config hatası (satır %d): '%s' için zamanlama iki kez tanımlanmış\n",
                satir_no, ad);
        return -1;
    }
    th->aralik_ms = aralik;
    return 0;
}

/* ---------------------------------------------------------------
 * Dosya okunduktan sonra bütünlük kontrolü
 * --------------------------------------------------------------- */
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
    /* En az bir üretici ve bir tüketici olmalı */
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

    /* Okunan her tampona yazan en az bir thread olmalı; yoksa o tampondan
     * okuyanlar hiç veri alamaz (eksik yapılandırma, kilitlenme değil). */
    for (int b = 0; b < cfg->tampon_sayisi; b++) {
        int okuyan = 0, yazan = 0;
        for (int i = 0; i < cfg->thread_sayisi; i++) {
            okuyan += (cfg->threadler[i].girdi_tampon == b);
            yazan  += (cfg->threadler[i].cikti_tampon == b);
        }
        if (okuyan > 0 && yazan == 0) {
            fprintf(stderr, "Config hatası: '%s' tamponundan okuyan var ama yazan yok\n",
                    cfg->tamponlar[b].ad);
            hata = 1;
        }
    }
    return hata ? -1 : 0;
}

/* ---------------------------------------------------------------
 * Dışarıya açık fonksiyonlar
 * --------------------------------------------------------------- */

int config_oku(const char *dosya_yolu, Yapilandirma *cfg)
{
    FILE *dosya = fopen(dosya_yolu, "r");
    if (dosya == NULL) {
        perror(dosya_yolu);      /* Örn. "config/x.cfg: No such file or directory" */
        return -1;
    }

    memset(cfg, 0, sizeof(*cfg));   /* Tüm alanları sıfırla */
    cfg->calisma_suresi_sn = -1;    /* -1 = t satırı henüz okunmadı */

    char satir_tamponu[SATIR_UZUNLUGU];
    int  satir_no = 0;
    int  sonuc = 0;
    int  deadlock_okundu = 0;      /* 'deadlock:' satırı daha önce görüldü mü */

    /* fgets: dosyadan bir satır okur; dosya bitince NULL döner */
    while (sonuc == 0 && fgets(satir_tamponu, sizeof(satir_tamponu), dosya) != NULL) {
        satir_no++;

        /* Satır tampona sığmadıysa (sonunda '\n' yok ve dosya bitmedi) satırın
         * geri kalanı bir sonraki fgets'e kayar ve ayrı bir satır sanılırdı. */
        if (strchr(satir_tamponu, '\n') == NULL && !feof(dosya)) {
            fprintf(stderr, "Config hatası (satır %d): satır çok uzun (en fazla %d karakter)\n",
                    satir_no, SATIR_UZUNLUGU - 2);
            sonuc = -1;
            break;
        }
        yorumu_sil(satir_tamponu);
        char *satir = kirp(satir_tamponu);

        if (satir[0] == '\0') {
            continue;                                  /* Boş satır: atla */
        }

        if (strchr(satir, '[') != NULL) {
            sonuc = tampon_satiri(cfg, satir, satir_no);
        } else if (strchr(satir, '>') != NULL) {
            sonuc = baglanti_satiri(cfg, satir, satir_no);
        } else if (strncmp(satir, "deadlock:", 9) == 0 && deadlock_okundu) {
            fprintf(stderr, "Config hatası (satır %d): 'deadlock:' satırı iki kez yazılmış\n",
                    satir_no);
            sonuc = -1;
        } else if (satir[0] == 't' && satir[1] == ':' && cfg->calisma_suresi_sn > 0) {
            fprintf(stderr, "Config hatası (satır %d): 't:' satırı iki kez yazılmış\n",
                    satir_no);
            sonuc = -1;
        } else if (strncmp(satir, "deadlock:", 9) == 0) {
            deadlock_okundu = 1;
            /* Kilitlenme deneyi modu: deadlock:1 açık, deadlock:0 kapalı */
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

    /* t satırı yoksa ödevdeki deney süresi olan 60 sn varsayılır */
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
               /* UTF-8 harfler hizayı bozmasın diye sabit uzunluklu metin */
               th->tur == THREAD_URETICI ? "üretici " : "tüketici",
               girdi, cikti, th->aralik_ms);
    }
    printf("====================================\n");
}
