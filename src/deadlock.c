/*
 * deadlock.c - Kilitlenme (deadlock) tespit modülü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * BEKLEME GRAFİĞİ (WAIT-FOR GRAPH):
 *   Her thread bir düğümdür. T1, T2'nin tuttuğu bir kilidi bekliyorsa
 *   grafiğe T1 -> T2 oku eklenir. Bir thread aynı anda yalnızca bir kilidi
 *   bekleyebildiği için her düğümden EN FAZLA BİR ok çıkar. Bu yüzden döngü
 *   bulmak kolaydır: bir düğümden başlayıp okları takip ederiz; aynı yolda
 *   daha önce geçtiğimiz bir düğüme geri gelirsek bir DÖNGÜ bulmuşuzdur.
 *   Döngü = döngüsel bekleme = KİLİTLENME.
 */
#include <stdio.h>
#include <string.h>
#include "deadlock.h"
#include "kilit.h"
#include "utils.h"

#define TARAMA_ARALIGI_MS   200    /* Dedektör kaç ms'de bir tarar            */
#define BLOKE_ESIGI_MS      1000   /* Bu süreden uzun bekleyen "bloke" sayılır */
#define RAPOR_ARALIGI_MS    2000   /* Bloke/çekişme raporu en sık bu aralıkta  */

static int kilitlenme_sayisi = 0;

int tespit_edilen_kilitlenme_sayisi(void)
{
    return kilitlenme_sayisi;
}

/*
 * Tarama sırasında kayıt tablosunun bir KOPYASI (anlık görüntü) alınır.
 * Böylece izleme kilidi kısa süre tutulur, loglar kopya üzerinden yazılır.
 */
typedef struct {
    char         ad[MAKS_AD];
    ThreadDurumu durum;
    int          bekledigi_sahip;        /* Ok: bu thread -> kilidin sahibi (-1 yok) */
    char         bekledigi_kilit[MAKS_AD];
    char         neden[40];
    double       bekleme_ms;             /* Ne kadar süredir bekliyor               */
} Goruntu;

/*
 * Bekleme grafiğinde döngü arar.
 * sonraki[i]: i'nin beklediği thread (-1: kimseyi beklemiyor)
 * Bulunan ilk döngüyü 'dongu' dizisine yazar, uzunluğunu döndürür (yoksa 0).
 */
static int dongu_bul(const int *sonraki, int n, int *dongu)
{
    int durum[MAKS_THREAD];   /* 0: ziyaret edilmedi, 1: şu anki yolda, 2: bitti */
    int yol[MAKS_THREAD];
    memset(durum, 0, sizeof(durum));

    for (int baslangic = 0; baslangic < n; baslangic++) {
        if (durum[baslangic] != 0) {
            continue;
        }
        int uzunluk = 0;
        int x = baslangic;
        /* Okları takip et: x -> sonraki[x] -> ... */
        while (x != -1 && durum[x] == 0) {
            durum[x] = 1;
            yol[uzunluk++] = x;
            x = sonraki[x];
        }
        if (x != -1 && durum[x] == 1) {
            /* Şu anki yolda olan bir düğüme geri döndük: DÖNGÜ! x'ten başlar. */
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
            durum[yol[i]] = 2;            /* Bu yoldan döngü çıkmadı */
        }
    }
    return 0;
}

static void tara(double *son_rapor_ms)
{
    Goruntu g[MAKS_THREAD];
    int sonraki[MAKS_THREAD];
    int n;
    int bekleyen_sayisi[MAKS_TAMPON];
    char kilit_adlari[MAKS_TAMPON][MAKS_AD];
    int kilit_sayisi;
    double simdi = gecen_ms();

    /* ---- 1) Anlık görüntü al (izleme kilidi kısa süre tutulur) ---- */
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
        strcpy(g[i].neden, t->bekleme_nedeni);
        g[i].bekleme_ms = simdi - t->bekleme_basi_ms;

        if (t->durum == DURUM_KILIT_BEKLIYOR && t->bekledigi_kilit != NULL) {
            /* Bekleme grafiğine ok: i -> kilidin sahibi */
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

    /* ---- 2) Döngüsel bekleme ara ---- */
    int dongu[MAKS_THREAD];
    int dongu_uzunlugu = dongu_bul(sonraki, n, dongu);
    int kurban = -1;
    if (dongu_uzunlugu > 0) {
        /* Döngüdeki thread'lerden biri zaten kurban seçildiyse ve henüz
         * geri çekilmediyse, aynı kilitlenmeyi ikinci kez sayma. */
        int zaten_secildi = 0;
        for (int i = 0; i < dongu_uzunlugu; i++) {
            if (thread_kayitlari[dongu[i]].kurban) {
                zaten_secildi = 1;
            }
        }
        if (!zaten_secildi) {
            /* ADİL KURBAN SEÇİMİ (açlığı önlemek için):
             * Döngüdekilerden şimdiye kadar EN AZ kurban seçilmiş olanı seç.
             * Böylece hep aynı thread geri çekilmez; çok kez geri çekilmiş
             * olan thread'in önceliği artar (yaşlandırma / aging fikri).
             * Eşitlik olursa daha büyük numaralı thread seçilir. */
            kurban = dongu[0];
            for (int i = 1; i < dongu_uzunlugu; i++) {
                int aday = dongu[i];
                int aday_sayi  = thread_kayitlari[aday].kurban_secilme;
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
    pthread_mutex_unlock(&izleme_kilidi);

    /* ---- 3) Kilitlenme raporu ---- */
    if (kurban >= 0) {
        char yol[256] = "";
        for (int i = 0; i < dongu_uzunlugu; i++) {
            strcat(yol, g[dongu[i]].ad);
            strcat(yol, " -> ");
        }
        strcat(yol, g[dongu[0]].ad);

        log_yaz("!!! KİLİTLENME (DEADLOCK) TESPİT EDİLDİ (#%d) !!!", kilitlenme_sayisi);
        log_yaz("    Döngüsel bekleme (bekleme grafiği): %s", yol);
        for (int i = 0; i < dongu_uzunlugu; i++) {
            Goruntu *x = &g[dongu[i]];
            log_yaz("    %s, %s kilidini %.0f ms'dir bekliyor (bu kilit %s'de)",
                    x->ad, x->bekledigi_kilit, x->bekleme_ms, g[x->bekledigi_sahip].ad);
        }
        log_yaz("    Çözüm: %s kurban seçildi, tuttuğu kilitleri bırakacak", g[kurban].ad);
    }

    /* ---- 4) Bloke thread ve kaynak çekişmesi raporu (seyrek) ---- */
    if (simdi - *son_rapor_ms < RAPOR_ARALIGI_MS) {
        return;
    }
    char bloke[512] = "";
    for (int i = 0; i < n; i++) {
        if (g[i].durum == DURUM_CALISIYOR || g[i].durum == DURUM_BITTI ||
            g[i].bekleme_ms < BLOKE_ESIGI_MS) {
            continue;
        }
        char parca[96];
        if (g[i].durum == DURUM_KILIT_BEKLIYOR) {
            snprintf(parca, sizeof(parca), " %s(%s kilidi, %.0f ms)",
                     g[i].ad, g[i].bekledigi_kilit, g[i].bekleme_ms);
        } else {
            snprintf(parca, sizeof(parca), " %s(%s, %.0f ms)",
                     g[i].ad, g[i].neden, g[i].bekleme_ms);
        }
        if (strlen(bloke) + strlen(parca) < sizeof(bloke)) {
            strcat(bloke, parca);
        }
    }
    char cekisme[256] = "";
    for (int k = 0; k < kilit_sayisi; k++) {
        if (bekleyen_sayisi[k] >= 2) {
            char parca[64];
            snprintf(parca, sizeof(parca), " %s kilidini %d thread bekliyor;",
                     kilit_adlari[k], bekleyen_sayisi[k]);
            strcat(cekisme, parca);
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

void *dedektor_calis(void *arg)
{
    (void)arg;                              /* Kullanılmıyor */
    double son_rapor_ms = 0;

    log_yaz("[DEDEKTÖR] Kilitlenme dedektörü başladı (her %d ms'de tarar)",
            TARAMA_ARALIGI_MS);
    while (!kapaniyor_mu()) {
        ms_uyu(TARAMA_ARALIGI_MS);
        tara(&son_rapor_ms);
    }
    log_yaz("[DEDEKTÖR] Durdu (toplam %d kilitlenme tespit edildi)", kilitlenme_sayisi);
    return NULL;
}
