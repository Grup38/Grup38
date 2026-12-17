/*
 * deadlock.h - Kilitlenme (deadlock) tespit modülü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Ayrı bir "dedektör" thread'i belirli aralıklarla kayıt tablosuna
 * (kilit.h) bakar ve şunları tespit eder:
 *   1) Döngüsel bekleme  : Bekleme grafiğinde (wait-for graph) döngü
 *   2) Bloke thread'ler  : Uzun süredir kilit veya tampon bekleyenler
 *   3) Kaynak çekişmesi  : Aynı kilidi aynı anda bekleyen birden çok thread
 * Döngü bulunursa bir "kurban" thread seçilir; kurban elindeki kilitleri
 * bırakıp geri çekilir ve kilitlenme çözülür.
 */
#ifndef DEADLOCK_H
#define DEADLOCK_H

/* Dedektör thread'inin fonksiyonu (pthread_create ile başlatılır).
 * arg: kullanılmaz (NULL verilir). Program kapanınca kendiliğinden biter. */
void *dedektor_calis(void *arg);

/* Program boyunca tespit edilen kilitlenme sayısı. */
int tespit_edilen_kilitlenme_sayisi(void);

#endif /* DEADLOCK_H */
