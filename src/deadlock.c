/*
 * deadlock.c - Kilitlenme (deadlock) tespit modülü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * İKİ TÜR KİLİTLENME TESPİT EDİLİR:
 *
 * 1) KİLİT (MUTEX) KİLİTLENMESİ - BEKLEME GRAFİĞİ (WAIT-FOR GRAPH):
 *    Her thread bir düğümdür. T1, T2'nin tuttuğu bir kilidi bekliyorsa
 *    grafiğe T1 -> T2 oku eklenir. Bir thread aynı anda yalnızca bir kilidi
 *    bekleyebildiği için her düğümden EN FAZLA BİR ok çıkar. Bir düğümden
 *    başlayıp okları takip ederiz; aynı yolda daha önce geçtiğimiz bir
 *    düğüme geri gelirsek DÖNGÜ (döngüsel bekleme) bulmuşuzdur.
 *    Çözüm: döngüden bir "kurban" seçilir, kilitlerini bırakıp geri çekilir.
 *
 * 2) TAMPON (KAYNAK) KİLİTLENMESİ - İNDİRGEME YÖNTEMİ:
 *    Dolu/boş tampon bekleyen bir thread'i TEK bir kişi değil, o tamponu
 *    boşaltabilecek / doldurabilecek HERHANGİ biri kurtarabilir. Bu yüzden
 *    basit ok takibi yetmez. Şöyle yapılır:
 *      - Bloke olmayan (çalışan/uyuyan) thread'ler "ilerleyebilir" sayılır.
 *      - Kilit bekleyen bir thread, kilidin sahibi ilerleyebiliyorsa ilerleyebilir.
 *      - Tamponda YER bekleyen thread, o tampondan OKUYAN ilerleyebilir biri
 *        varsa; ÖĞE bekleyen thread, o tampona YAZAN ilerleyebilir biri
 *        varsa ilerleyebilir.
 *      - Bu kurallar artık yeni kimseyi işaretlemeyene kadar tekrarlanır.
 *    Sonunda işaretlenemeyen bloke thread'ler birbirini sonsuza kadar
 *    bekliyor demektir: KİLİTLENME. (Bu tür için otomatik kurban seçilmez,
 *    çünkü kurtarmak bir öğeyi çöpe atmayı gerektirir; yalnızca raporlanır.)
 */
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "deadlock.h"
#include "kilit.h"
#include "utils.h"

#define TARAMA_ARALIGI_MS   200    /* Dedektör kaç ms'de bir tarar            */
#define BLOKE_ESIGI_MS      1000   /* Bu süreden uzun bekleyen "bloke" sayılır */
#define TAMPON_ESIGI_MS     500    /* Tampon kilitlenmesi sayılması için grubun
                                      tamamının en az bu kadar beklemiş olması
                                      gerekir (anlık durumlar yanlış alarm
                                      vermesin diye)                          */
#define RAPOR_ARALIGI_MS    2000   /* Bloke/çekişme raporu en sık bu aralıkta  */

/* Metin dizilerinin boyutları: en kötü durumda bile taşmayacak şekilde
 * en fazla thread / tampon sayısı ve ad uzunluğuna göre hesaplanır. */
#define YOL_BOYUTU      (MAKS_THREAD * (MAKS_AD + 4) + MAKS_AD + 1)
#define BLOKE_BOYUTU    (MAKS_THREAD * 96)
#define CEKISME_BOYUTU  (MAKS_TAMPON * 64)

static int kilitlenme_sayisi = 0;

/* tara() hem dedektör thread'inden hem de program sonundaki son taramada
 * ana thread'den çağrılabilir; ikisi aynı anda çalışmasın diye kilit. */
static pthread_mutex_t tarama_kilidi = PTHREAD_MUTEX_INITIALIZER;

/* Aynı tampon kilitlenmesini her taramada yeniden saymamak için,
 * en son raporlanan kilitlenmiş thread kümesi saklanır. */
static int son_kume[MAKS_THREAD];
static int son_kume_boyutu = 0;

int tespit_edilen_kilitlenme_sayisi(void)
{
    return kilitlenme_sayisi;
}

/*
 * Metin dizisinin sonuna, dizinin boyutunu ASLA aşmadan ekleme yapar.
 * (strcat sınır kontrolü yapmadığı için taşmaya yol açabilir.)
 */
static void guvenli_ekle(char *hedef, size_t boyut, const char *bicim, ...)
{
    size_t dolu = strlen(hedef);
    if (dolu + 1 >= boyut) {
        return;                             /* Yer kalmadı: ekleme yapma */
    }
    va_list argumanlar;
    va_start(argumanlar, bicim);
    vsnprintf(hedef + dolu, boyut - dolu, bicim, argumanlar);
    va_end(argumanlar);
}

/*
 * Tarama sırasında kayıt tablosunun bir KOPYASI (anlık görüntü) alınır.
 * Böylece izleme kilidi kısa süre tutulur, loglar kopya üzerinden yazılır.
 */
typedef struct {
    char          ad[MAKS_AD];
    ThreadDurumu  durum;
    int           bekledigi_sahip;        /* Ok: bu thread -> kilidin sahibi (-1 yok) */
    char          bekledigi_kilit[MAKS_AD];
    const IzlenenKilit *kosul_kilidi;     /* Tampon beklerken: hangi tampon        */
    int           yer_bekliyor;
    const IzlenenKilit *girdi_kilidi;
    const IzlenenKilit *cikti_kilidi;
    char          neden[40];
    double        bekleme_ms;             /* Ne kadar süredir bekliyor             */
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

/*
 * Tampon (kaynak) kilitlenmesi için indirgeme yöntemi (dosya başındaki açıklama).
 * Hiçbir zaman ilerleyemeyecek bloke thread'leri 'kume' dizisine yazar,
 * sayısını döndürür. Kümede en az bir tampon bekleyen yoksa 0 döner
 * (saf kilit beklemeleri döngü aramasıyla ele alınır).
 */
static int tampon_kilitlenmesi_bul(const Goruntu *g, int n, int *kume)
{
    int ilerler[MAKS_THREAD];
    for (int i = 0; i < n; i++) {
        ilerler[i] = (g[i].durum == DURUM_CALISIYOR);
    }

    int degisti = 1;
    while (degisti) {                          /* Yeni kimse işaretlenmeyene kadar */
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
                    /* YER bekliyorsa: o tampondan okuyan biri kurtarabilir.
                     * ÖĞE bekliyorsa: o tampona yazan biri kurtarabilir. */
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
            /* Anlık bir durum olmadığından emin olmak için: hepsi en az
             * TAMPON_ESIGI_MS süredir bekliyor olmalı. */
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

static void tara_kilitsiz(double *son_rapor_ms, int sadece_tampon);

static void tara(double *son_rapor_ms, int sadece_tampon)
{
    pthread_mutex_lock(&tarama_kilidi);
    tara_kilitsiz(son_rapor_ms, sadece_tampon);
    pthread_mutex_unlock(&tarama_kilidi);
}

static double son_rapor_zamani = 0;

void dedektor_son_tarama(void)
{
    /* Son taramada YALNIZCA tampon kilitlenmesi aranır. Kilit döngüleri
     * normal taramalarda zaten yakalanıp kurbanla çözülür; kapanıştan hemen
     * önce yeni bir kurban seçmek anlamsızdır (kurban geri çekilemeden
     * kapanış başlar) ve kilitlenme/kurban sayılarını tutarsız yapar. */
    if (!kapaniyor_mu()) {
        tara(&son_rapor_zamani, 1);
    }
}

/* sadece_tampon: 1 ise kilit döngüsü için kurban seçilmez ve sayılmaz */
static void tara_kilitsiz(double *son_rapor_ms, int sadece_tampon)
{
    /* Normal tarama, tarama kilidini beklerken kapanış başlamış olabilir
     * (ana thread o sırada son taramayı yapıyordur). Kapanıştan sonra yeni
     * kurban seçmek anlamsız olduğundan bu durumda tarama yapılmaz. */
    if (!sadece_tampon && kapaniyor_mu()) {
        return;
    }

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
        g[i].kosul_kilidi = t->kosul_kilidi;
        g[i].yer_bekliyor = t->yer_bekliyor;
        g[i].girdi_kilidi = t->girdi_kilidi;
        g[i].cikti_kilidi = t->cikti_kilidi;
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

    /* ---- 2) Kilit (mutex) döngüsü ara ---- */
    int dongu[MAKS_THREAD];
    int dongu_uzunlugu = dongu_bul(sonraki, n, dongu);
    int kurban = -1;
    if (dongu_uzunlugu > 0 && !sadece_tampon) {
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

    /* ---- 3) Kilit döngüsü yoksa tampon (kaynak) kilitlenmesi ara ---- */
    int kume[MAKS_THREAD];
    int kume_boyutu = 0;
    int yeni_tampon_kilitlenmesi = 0;
    if (dongu_uzunlugu == 0) {
        kume_boyutu = tampon_kilitlenmesi_bul(g, n, kume);
        if (kume_boyutu > 0) {
            /* Aynı küme bir önceki raporla aynıysa tekrar sayma */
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
            son_kume_boyutu = 0;            /* Kilitlenme çözüldü */
        }
    }
    int rapor_no = kilitlenme_sayisi;
    pthread_mutex_unlock(&izleme_kilidi);

    /* ---- 4) Kilit kilitlenmesi raporu ---- */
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

    /* ---- 5) Tampon kilitlenmesi raporu ---- */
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

    /* ---- 6) Bloke thread ve kaynak çekişmesi raporu (seyrek) ---- */
    /* Son taramada yalnızca tampon kilitlenmesi raporlanır; bloke/çekişme
     * satırları normal taramalarda belirli aralıklarla yazılır. */
    if (sadece_tampon || simdi - *son_rapor_ms < RAPOR_ARALIGI_MS) {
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

void *dedektor_calis(void *arg)
{
    (void)arg;                              /* Kullanılmıyor */

    log_yaz("[DEDEKTÖR] Kilitlenme dedektörü başladı (her %d ms'de tarar)",
            TARAMA_ARALIGI_MS);
    while (!kapaniyor_mu()) {
        ms_uyu(TARAMA_ARALIGI_MS);
        if (kapaniyor_mu()) {
            break;
        }
        tara(&son_rapor_zamani, 0);
    }
    log_yaz("[DEDEKTÖR] Durdu (toplam %d kilitlenme tespit edildi)", kilitlenme_sayisi);
    return NULL;
}
