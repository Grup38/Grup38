#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "deadlock.h"
#include "kilit.h"
#include "utils.h"

#define TARAMA_ARALIGI_MS 200
#define BLOKE_ESIGI_MS 1000
#define TAMPON_ESIGI_MS 500
#define RAPOR_ARALIGI_MS 2000

#define YOL_BOYUTU (MAKS_THREAD * (MAKS_AD + 4) + MAKS_AD + 1)
#define BLOKE_BOYUTU (MAKS_THREAD * 96)
#define CEKISME_BOYUTU (MAKS_TAMPON * 64)

static int kilitlenme_sayisi = 0;
static pthread_mutex_t tarama_kilidi = PTHREAD_MUTEX_INITIALIZER;
static int son_kume[MAKS_THREAD];
static int son_kume_boyutu = 0;
static double son_rapor_zamani = 0;

int tespit_edilen_kilitlenme_sayisi(void)
{
    return kilitlenme_sayisi;
}

static void guvenli_ekle(char *hedef, size_t boyut, const char *bicim, ...)
{
    size_t dolu = strlen(hedef);
    if (dolu + 1 >= boyut) {
        return;
    }
    va_list argumanlar;
    va_start(argumanlar, bicim);
    vsnprintf(hedef + dolu, boyut - dolu, bicim, argumanlar);
    va_end(argumanlar);
}

typedef struct {
    char ad[MAKS_AD];
    ThreadDurumu durum;
    int bekledigi_sahip;
    char bekledigi_kilit[MAKS_AD];
    const IzlenenKilit *kosul_kilidi;
    int yer_bekliyor;
    const IzlenenKilit *girdi_kilidi;
    const IzlenenKilit *cikti_kilidi;
    char neden[40];
    double bekleme_ms;
} Goruntu;

// bekleme grafiginde dongu ara (varsa uzunlugunu dondurur)
static int dongu_bul(const int *sonraki, int n, int *dongu)
{
    int durum[MAKS_THREAD]; // 0: gorulmedi, 1: aktif yol, 2: tamamlandi
    int yol[MAKS_THREAD];
    memset(durum, 0, sizeof(durum));

    for (int baslangic = 0; baslangic < n; baslangic++) {
        if (durum[baslangic] != 0) {
            continue;
        }
        int uzunluk = 0;
        int x = baslangic;
        while (x != -1 && durum[x] == 0) {
            durum[x] = 1;
            yol[uzunluk++] = x;
            x = sonraki[x];
        }
        if (x != -1 && durum[x] == 1) {
            int d = 0, i = 0;
            while (yol[i] != x) {
                i++;
            }
            for (; i < uzunluk; i++) {
                dongu[d++] = yol[i];
            }
            return d;
        }
        for (int i = 0; i < uzunluk; i++) {
            durum[yol[i]] = 2;
        }
    }
    return 0;
}

// tampon dolu/bos beklemelerinden olusan kilitlenmeleri indirgeme ile bul
static int tampon_kilitlenmesi_bul(const Goruntu *g, int n, int *kume)
{
    int ilerler[MAKS_THREAD];
    for (int i = 0; i < n; i++) {
        ilerler[i] = (g[i].durum == DURUM_CALISIYOR);
    }

    int degisti = 1;
    while (degisti) {
        degisti = 0;
        for (int i = 0; i < n; i++) {
            if (ilerler[i]) {
                continue;
            }
            int kurtulur = 0;
            if (g[i].durum == DURUM_KILIT_BEKLIYOR) {
                int sahip = g[i].bekledigi_sahip;
                kurtulur = (sahip < 0 || ilerler[sahip]);
            } else if (g[i].durum == DURUM_KOSUL_BEKLIYOR) {
                for (int j = 0; j < n && !kurtulur; j++) {
                    if (!ilerler[j]) {
                        continue;
                    }
                    if (g[i].yer_bekliyor ? (g[j].girdi_kilidi == g[i].kosul_kilidi)
                                          : (g[j].cikti_kilidi == g[i].kosul_kilidi)) {
                        kurtulur = 1;
                    }
                }
            }
            if (kurtulur) {
                ilerler[i] = 1;
                degisti = 1;
            }
        }
    }

    int boyut = 0, tampon_bekleyen = 0;
    for (int i = 0; i < n; i++) {
        if (!ilerler[i] && (g[i].durum == DURUM_KILIT_BEKLIYOR ||
                            g[i].durum == DURUM_KOSUL_BEKLIYOR)) {
            if (g[i].bekleme_ms < TAMPON_ESIGI_MS) {
                return 0;
            }
            kume[boyut++] = i;
            if (g[i].durum == DURUM_KOSUL_BEKLIYOR) {
                tampon_bekleyen = 1;
            }
        }
    }
    return tampon_bekleyen ? boyut : 0;
}

static void tara_kilitsiz(double *son_rapor_ms)
{
    Goruntu g[MAKS_THREAD];
    int sonraki[MAKS_THREAD];
    int n;
    int bekleyen_sayisi[MAKS_TAMPON];
    char kilit_adlari[MAKS_TAMPON][MAKS_AD];
    int kilit_sayisi;
    double simdi = gecen_ms();

    // izleme kilidini kisa tutmak icin tablo kopyalaniyor
    pthread_mutex_lock(&izleme_kilidi);
    n = kayitli_thread_sayisi;
    kilit_sayisi = kayitli_kilit_sayisi;
    for (int k = 0; k < kilit_sayisi; k++) {
        strcpy(kilit_adlari[k], kilit_listesi[k]->ad);
        bekleyen_sayisi[k] = 0;
    }
    for (int i = 0; i < n; i++) {
        ThreadKaydi *t = &thread_kayitlari[i];
        strcpy(g[i].ad, t->ad);
        g[i].durum = t->durum;
        g[i].bekledigi_sahip = -1;
        g[i].bekledigi_kilit[0] = '\0';
        g[i].kosul_kilidi = t->kosul_kilidi;
        g[i].yer_bekliyor = t->yer_bekliyor;
        g[i].girdi_kilidi = t->girdi_kilidi;
        g[i].cikti_kilidi = t->cikti_kilidi;
        strcpy(g[i].neden, t->bekleme_nedeni);
        g[i].bekleme_ms = simdi - t->bekleme_basi_ms;

        if (t->durum == DURUM_KILIT_BEKLIYOR && t->bekledigi_kilit != NULL) {
            g[i].bekledigi_sahip = t->bekledigi_kilit->sahip;
            strcpy(g[i].bekledigi_kilit, t->bekledigi_kilit->ad);
            for (int k = 0; k < kilit_sayisi; k++) {
                if (kilit_listesi[k] == t->bekledigi_kilit) {
                    bekleyen_sayisi[k]++;
                }
            }
        }
        sonraki[i] = g[i].bekledigi_sahip;
    }

    int dongu[MAKS_THREAD];
    int dongu_uzunlugu = dongu_bul(sonraki, n, dongu);
    int kurban = -1;
    if (dongu_uzunlugu > 0) {
        int zaten_secildi = 0;
        for (int i = 0; i < dongu_uzunlugu; i++) {
            if (thread_kayitlari[dongu[i]].kurban) {
                zaten_secildi = 1;
            }
        }
        if (!zaten_secildi) {
            // aclik olmamasi icin en az kurban secilen thread secilir
            kurban = dongu[0];
            for (int i = 1; i < dongu_uzunlugu; i++) {
                int aday = dongu[i];
                int aday_sayi = thread_kayitlari[aday].kurban_secilme;
                int kurban_sayi = thread_kayitlari[kurban].kurban_secilme;
                if (aday_sayi < kurban_sayi ||
                    (aday_sayi == kurban_sayi && aday > kurban)) {
                    kurban = aday;
                }
            }
            thread_kayitlari[kurban].kurban = 1;
            thread_kayitlari[kurban].kurban_secilme++;
            kilitlenme_sayisi++;
        }
    }

    int kume[MAKS_THREAD];
    int kume_boyutu = 0;
    int yeni_tampon_kilitlenmesi = 0;
    if (dongu_uzunlugu == 0) {
        kume_boyutu = tampon_kilitlenmesi_bul(g, n, kume);
        if (kume_boyutu > 0) {
            int ayni = (kume_boyutu == son_kume_boyutu);
            for (int i = 0; ayni && i < kume_boyutu; i++) {
                ayni = (kume[i] == son_kume[i]);
            }
            if (!ayni) {
                yeni_tampon_kilitlenmesi = 1;
                kilitlenme_sayisi++;
                memcpy(son_kume, kume, sizeof(int) * kume_boyutu);
                son_kume_boyutu = kume_boyutu;
            }
        } else {
            son_kume_boyutu = 0;
        }
    }
    int rapor_no = kilitlenme_sayisi;
    pthread_mutex_unlock(&izleme_kilidi);

    if (kurban >= 0) {
        char yol[YOL_BOYUTU] = "";
        for (int i = 0; i < dongu_uzunlugu; i++) {
            guvenli_ekle(yol, sizeof(yol), "%s -> ", g[dongu[i]].ad);
        }
        guvenli_ekle(yol, sizeof(yol), "%s", g[dongu[0]].ad);

        log_yaz("!!! KİLİTLENME (DEADLOCK) TESPİT EDİLDİ (#%d) !!!", rapor_no);
        log_yaz("    Tür: kilit (mutex) döngüsü");
        log_yaz("    Döngüsel bekleme (bekleme grafiği): %s", yol);
        for (int i = 0; i < dongu_uzunlugu; i++) {
            Goruntu *x = &g[dongu[i]];
            log_yaz("    %s, %s kilidini %.0f ms'dir bekliyor (bu kilit %s'de)",
                    x->ad, x->bekledigi_kilit, x->bekleme_ms, g[x->bekledigi_sahip].ad);
        }
        log_yaz("    Çözüm: %s kurban seçildi, tuttuğu kilitleri bırakacak", g[kurban].ad);
    }

    if (yeni_tampon_kilitlenmesi) {
        log_yaz("!!! KİLİTLENME (DEADLOCK) TESPİT EDİLDİ (#%d) !!!", rapor_no);
        log_yaz("    Tür: tampon (kaynak) kilitlenmesi - %d thread birbirini bekliyor",
                kume_boyutu);
        for (int i = 0; i < kume_boyutu; i++) {
            Goruntu *x = &g[kume[i]];
            if (x->durum == DURUM_KILIT_BEKLIYOR) {
                log_yaz("    %s, %s kilidini %.0f ms'dir bekliyor (kilit %s'de, o da bloke)",
                        x->ad, x->bekledigi_kilit, x->bekleme_ms,
                        x->bekledigi_sahip >= 0 ? g[x->bekledigi_sahip].ad : "-");
            } else {
                log_yaz("    %s: %s, %.0f ms'dir bekliyor; %s thread'lerin hepsi de bloke",
                        x->ad, x->neden, x->bekleme_ms,
                        x->yer_bekliyor ? "bu tampondan okuyup yer açabilecek"
                                        : "bu tampona öğe koyabilecek");
            }
        }
        log_yaz("    Bu kilitlenme kendiliğinden çözülemez; program sonunda kapanışla sonlanır.");
    }

    if (simdi - *son_rapor_ms < RAPOR_ARALIGI_MS) {
        return;
    }
    char bloke[BLOKE_BOYUTU] = "";
    for (int i = 0; i < n; i++) {
        if (g[i].durum == DURUM_CALISIYOR || g[i].durum == DURUM_BITTI ||
            g[i].bekleme_ms < BLOKE_ESIGI_MS) {
            continue;
        }
        if (g[i].durum == DURUM_KILIT_BEKLIYOR) {
            guvenli_ekle(bloke, sizeof(bloke), " %s(%s kilidi, %.0f ms)",
                         g[i].ad, g[i].bekledigi_kilit, g[i].bekleme_ms);
        } else {
            guvenli_ekle(bloke, sizeof(bloke), " %s(%s, %.0f ms)",
                         g[i].ad, g[i].neden, g[i].bekleme_ms);
        }
    }
    char cekisme[CEKISME_BOYUTU] = "";
    for (int k = 0; k < kilit_sayisi; k++) {
        if (bekleyen_sayisi[k] >= 2) {
            guvenli_ekle(cekisme, sizeof(cekisme), " %s kilidini %d thread bekliyor;",
                         kilit_adlari[k], bekleyen_sayisi[k]);
        }
    }
    if (bloke[0] != '\0') {
        log_yaz("[DEDEKTÖR] Bloke thread'ler (>%d ms):%s", BLOKE_ESIGI_MS, bloke);
    }
    if (cekisme[0] != '\0') {
        log_yaz("[DEDEKTÖR] Kaynak çekişmesi:%s", cekisme);
    }
    if (bloke[0] != '\0' || cekisme[0] != '\0') {
        *son_rapor_ms = simdi;
    }
}

static void tara(double *son_rapor_ms)
{
    pthread_mutex_lock(&tarama_kilidi);
    tara_kilitsiz(son_rapor_ms);
    pthread_mutex_unlock(&tarama_kilidi);
}

void dedektor_son_tarama(void)
{
    tara(&son_rapor_zamani);
}

void *dedektor_calis(void *arg)
{
    (void)arg;

    log_yaz("[DEDEKTÖR] Kilitlenme dedektörü başladı (her %d ms'de tarar)",
            TARAMA_ARALIGI_MS);
    while (!kapaniyor_mu()) {
        ms_uyu(TARAMA_ARALIGI_MS);
        if (kapaniyor_mu()) {
            break;
        }
        tara(&son_rapor_zamani);
    }
    log_yaz("[DEDEKTÖR] Durdu (toplam %d kilitlenme tespit edildi)", kilitlenme_sayisi);
    return NULL;
}
