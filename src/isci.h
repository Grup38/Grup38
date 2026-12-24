/*
 * isci.h - Üretici ve tüketici iş parçacıklarının ortak tanımları
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Her thread'e başlarken bir IsciBilgi yapısı verilir. Thread, ne iş
 * yapacağını (hangi tampondan okuyup hangisine yazacağını, ne sıklıkla
 * çalışacağını) bu yapıdan öğrenir.
 */
#ifndef ISCI_H
#define ISCI_H

#include "config.h"
#include "buffer.h"

typedef struct {
    const ThreadAyar *ayar;    /* Config'ten gelen ayarlar (ad, tür, aralık) */
    int     no;                /* Thread'in sıra numarası (1'den başlar)     */
    int     id;                /* Kayıt tablosundaki kimliği (no - 1)        */
    int     ic_ice_kilit;      /* 1 ise aktarım iki kilidi iç içe alarak yapılır */
    Tampon *girdi;             /* Okunacak tampon (üreticide NULL)           */
    Tampon *cikti;             /* Yazılacak tampon (tüketicide NULL olabilir) */
    long    islem_sayisi;      /* Üretilen / tüketilen öğe sayısı            */
    long    kurban_sayisi;     /* Kilitlenme çözmek için kaç kez geri çekildi */
    long    yolda_kalan;       /* Kapanışta alınmış ama aktarılamamış öğe sayısı */
} IsciBilgi;

/* pthread_create ile başlatılacak thread fonksiyonları.
 * Parametre olarak IsciBilgi* alırlar (void* olarak gelir). */
void *uretici_calis(void *arg);
void *tuketici_calis(void *arg);

#endif /* ISCI_H */
