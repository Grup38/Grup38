/*
 * kilit.c - İzlenen kilit (mutex) ve thread kayıt sistemi
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Kilit sırası kuralı (bu modülün kendisinin kilitlenmemesi için):
 *   izleme_kilidi her zaman KISA süre tutulur ve o sırada başka hiçbir
 *   kilit alınmaz. Böylece izleme_kilidi bir döngünün parçası olamaz.
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include "kilit.h"
#include "utils.h"

/* Kilit beklerken kaç ms'de bir "kapanış / kurban" kontrolü yapılacağı */
#define KONTROL_ARALIGI_MS 50

pthread_mutex_t izleme_kilidi = PTHREAD_MUTEX_INITIALIZER;
ThreadKaydi     thread_kayitlari[MAKS_THREAD];
int             kayitli_thread_sayisi = 0;
IzlenenKilit   *kilit_listesi[MAKS_TAMPON];
int             kayitli_kilit_sayisi = 0;


void izleme_baslat(const Yapilandirma *cfg)
{
    pthread_mutex_lock(&izleme_kilidi);
    kayitli_thread_sayisi = cfg->thread_sayisi;
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        memset(&thread_kayitlari[i], 0, sizeof(ThreadKaydi));
        strcpy(thread_kayitlari[i].ad, cfg->threadler[i].ad);
        thread_kayitlari[i].durum = DURUM_CALISIYOR;
    }
    pthread_mutex_unlock(&izleme_kilidi);
}

const char *thread_adi(int id)
{
    if (id < 0) {
        return "ANA";
    }
    return thread_kayitlari[id].ad;
}

void kapanisi_baslat(void)
{
    kapanis_bildir();               /* utils: bayrağı kur, uyuyanları uyandır */
}

int kapaniyor_mu(void)
{
    return kapanis_bildirildi_mi();
}

void izleme_rol_ayarla(int id, IzlenenKilit *girdi_kilidi, IzlenenKilit *cikti_kilidi)
{
    pthread_mutex_lock(&izleme_kilidi);
    thread_kayitlari[id].girdi_kilidi = girdi_kilidi;
    thread_kayitlari[id].cikti_kilidi = cikti_kilidi;
    pthread_mutex_unlock(&izleme_kilidi);
}

void kilit_olustur(IzlenenKilit *k, const char *ad)
{
    pthread_mutex_init(&k->mutex, NULL);
    strncpy(k->ad, ad, MAKS_AD - 1);
    k->ad[MAKS_AD - 1] = '\0';
    k->sahip = -1;
    k->alinma_sayisi = 0;
    k->cekisme_sayisi = 0;
    k->vazgecme_sayisi = 0;

    /* Dedektör tüm kilitleri görebilsin diye listeye ekle */
    pthread_mutex_lock(&izleme_kilidi);
    if (kayitli_kilit_sayisi < MAKS_TAMPON) {
        kilit_listesi[kayitli_kilit_sayisi++] = k;
    }
    pthread_mutex_unlock(&izleme_kilidi);
}

void kilit_yok_et(IzlenenKilit *k)
{
    pthread_mutex_destroy(&k->mutex);
}

/* Kilit alındıktan sonra kayıt tablosunu günceller (izleme_kilidi tutulmadan çağrılır). */
static void alindi_olarak_kaydet(IzlenenKilit *k, int id, double bekleme_basi, int bekledi)
{
    pthread_mutex_lock(&izleme_kilidi);
    k->sahip = id;
    if (id >= 0) {
        /* İstatistiklere yalnızca üretici/tüketici thread'leri sayılır; ana
         * thread'in kapanışta tamponu kapatmak için aldığı kilit sayılmaz. */
        k->alinma_sayisi++;
    }
    if (id >= 0) {
        /* Dedektör bu thread'i kurban seçmiş olabilir; ama thread, zaman aşımı
         * kontrolüne gelmeden kilidi normal yoldan aldıysa kurbanlık artık
         * geçersizdir. Bayrak açık kalırsa bir sonraki normal beklemede yanlış
         * geri çekilmeye veya yeni bir kilitlenmenin sayılmamasına yol açar. */
        thread_kayitlari[id].kurban = 0;
    }
    if (id >= 0 && bekledi) {
        thread_kayitlari[id].durum = DURUM_CALISIYOR;
        thread_kayitlari[id].bekledigi_kilit = NULL;
        thread_kayitlari[id].toplam_bloke_ms += gecen_ms() - bekleme_basi;
    }
    pthread_mutex_unlock(&izleme_kilidi);

    if (id >= 0 && ayrintili_log()) {
        log_yaz("%s, %s kilidini aldı", thread_adi(id), k->ad);
    }
}

int kilit_al(IzlenenKilit *k, int id)
{
    /* 1) Önce beklemeden almayı dene (trylock). Kilit boştaysa hemen alınır. */
    if (pthread_mutex_trylock(&k->mutex) == 0) {
        alindi_olarak_kaydet(k, id, 0, 0);
        return 0;
    }

    /* 2) Kilit başkasında: bu bir ÇEKİŞME. Beklediğimizi tabloya yaz. */
    double basla = gecen_ms();
    int sahip;
    pthread_mutex_lock(&izleme_kilidi);
    if (id >= 0) {
        k->cekisme_sayisi++;            /* Ana thread'in beklemesi sayılmaz */
    }
    sahip = k->sahip;
    if (id >= 0) {
        thread_kayitlari[id].durum = DURUM_KILIT_BEKLIYOR;
        thread_kayitlari[id].bekledigi_kilit = k;
        thread_kayitlari[id].bekleme_basi_ms = basla;
    }
    pthread_mutex_unlock(&izleme_kilidi);

    if (id >= 0 && ayrintili_log()) {
        if (sahip >= 0) {
            log_yaz("%s, %s kilidini bekliyor (kilit şu an %s'de)",
                    thread_adi(id), k->ad, thread_adi(sahip));
        } else {
            /* Sahip bilgisi henüz tabloya yazılmamış (kilit el değiştiriyor) */
            log_yaz("%s, %s kilidini bekliyor", thread_adi(id), k->ad);
        }
    }

    /* 3) Kısa aralıklarla beklemeye çalış. Her aralığın sonunda program
     *    kapanıyor mu veya kurban seçildik mi diye bak. */
    while (1) {
        struct timespec son_an;
        clock_gettime(CLOCK_REALTIME, &son_an);      /* timedlock gerçek saati ister */
        son_an.tv_nsec += KONTROL_ARALIGI_MS * 1000000L;
        if (son_an.tv_nsec >= 1000000000L) {
            son_an.tv_sec++;
            son_an.tv_nsec -= 1000000000L;
        }

        int sonuc = pthread_mutex_timedlock(&k->mutex, &son_an);
        if (sonuc == 0) {
            break;                                   /* Kilit alındı */
        }
        if (sonuc != ETIMEDOUT || id < 0) {
            continue;                                /* Ana thread vazgeçmez */
        }

        /* Süre doldu, kilit hâlâ alınamadı: vazgeçmeli miyiz?
         * Kapanış bilgisi izleme_kilidi ALINMADAN okunur; çünkü kapaniyor_mu()
         * kendi içinde başka bir kilit (uyku kilidi) alır ve izleme_kilidi
         * tutulurken başka kilit almama kuralını bozmamak gerekir. */
        int kapanis_var = kapaniyor_mu();
        pthread_mutex_lock(&izleme_kilidi);
        int kurban = thread_kayitlari[id].kurban;
        if (kurban || kapanis_var) {
            k->vazgecme_sayisi++;
            thread_kayitlari[id].kurban = 0;
            thread_kayitlari[id].durum = DURUM_CALISIYOR;
            thread_kayitlari[id].bekledigi_kilit = NULL;
            thread_kayitlari[id].toplam_bloke_ms += gecen_ms() - basla;
            pthread_mutex_unlock(&izleme_kilidi);
            return kurban ? -2 : -1;                 /* Kilit ALINMADAN dön */
        }
        pthread_mutex_unlock(&izleme_kilidi);
    }

    alindi_olarak_kaydet(k, id, basla, 1);
    return 0;
}

void kilit_birak(IzlenenKilit *k, int id)
{
    /* Log, kilit HÂLÂ elimizdeyken yazılır. Bırakıldıktan sonra yazılsaydı,
     * kilidi hemen alan başka bir thread'in "aldı" satırı bizim "bıraktı"
     * satırımızdan önce görünebilir ve logda iki thread aynı kilidi aynı
     * anda tutuyormuş gibi bir görüntü oluşurdu. */
    if (id >= 0 && ayrintili_log()) {
        log_yaz("%s, %s kilidini bıraktı", thread_adi(id), k->ad);
    }

    pthread_mutex_lock(&izleme_kilidi);
    k->sahip = -1;
    pthread_mutex_unlock(&izleme_kilidi);

    pthread_mutex_unlock(&k->mutex);
}

void kosul_bekle(pthread_cond_t *kosul, IzlenenKilit *k, int id,
                 int yer_bekliyor, const char *neden)
{
    /* Log, kilit hâlâ elimizdeyken ve tabloda hâlâ bizim görünürken yazılır */
    if (id >= 0 && ayrintili_log()) {
        log_yaz("%s bekliyor: %s (%s kilidini bıraktı)", thread_adi(id), neden, k->ad);
    }

    /* Bekleme süresi log yazıldıktan SONRA başlatılır; böylece ekrana yazma
     * süresi bloke süresine eklenmez. */
    double basla = gecen_ms();

    /* pthread_cond_wait kilidi bırakacak: tabloda da kilidi boş göster */
    pthread_mutex_lock(&izleme_kilidi);
    k->sahip = -1;
    if (id >= 0) {
        thread_kayitlari[id].durum = DURUM_KOSUL_BEKLIYOR;
        thread_kayitlari[id].kosul_kilidi = k;
        thread_kayitlari[id].yer_bekliyor = yer_bekliyor;
        strncpy(thread_kayitlari[id].bekleme_nedeni, neden,
                sizeof(thread_kayitlari[id].bekleme_nedeni) - 1);
        thread_kayitlari[id].bekleme_basi_ms = basla;
    }
    pthread_mutex_unlock(&izleme_kilidi);

    pthread_cond_wait(kosul, &k->mutex);    /* Uyu; uyanınca kilit yine bizde */

    pthread_mutex_lock(&izleme_kilidi);
    k->sahip = id;
    if (id >= 0) {
        thread_kayitlari[id].durum = DURUM_CALISIYOR;
        thread_kayitlari[id].kosul_kilidi = NULL;
        thread_kayitlari[id].toplam_bloke_ms += gecen_ms() - basla;
    }
    pthread_mutex_unlock(&izleme_kilidi);

    if (id >= 0 && ayrintili_log()) {
        log_yaz("%s uyandı ve %s kilidini geri aldı", thread_adi(id), k->ad);
    }
}

void thread_bitti(int id)
{
    pthread_mutex_lock(&izleme_kilidi);
    thread_kayitlari[id].durum = DURUM_BITTI;
    pthread_mutex_unlock(&izleme_kilidi);
}
