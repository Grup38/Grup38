/*
 * deadlock.h - Kilitlenme (deadlock) tespit modülü
 * Grup 38 - İşletim Sistemleri Dönem Projesi
 *
 * Ayrı bir "dedektör" thread'i belirli aralıklarla kayıt tablosuna
 * (kilit.h) bakar ve şunları tespit eder:
 *   1) Döngüsel bekleme  : Bekleme grafiğinde (wait-for graph) kilit döngüsü
 *   2) Tampon kilitlenmesi: Dolu/boş tamponlar yüzünden birbirini sonsuza
 *                          kadar bekleyen thread grupları
 *   3) Bloke thread'ler  : Uzun süredir kilit veya tampon bekleyenler
 *   4) Kaynak çekişmesi  : Aynı kilidi aynı anda bekleyen birden çok thread
 * Kilit döngüsü bulunursa bir "kurban" thread seçilir; kurban elindeki
 * kilitleri bırakıp geri çekilir ve kilitlenme çözülür.
 */
#ifndef DEADLOCK_H
#define DEADLOCK_H

/* Dedektör thread'inin fonksiyonu (pthread_create ile başlatılır).
 * arg: kullanılmaz (NULL verilir). Program kapanınca kendiliğinden biter. */
void *dedektor_calis(void *arg);

/* Program kapanmadan hemen önce ana thread tarafından çağrılır: son bir
 * tarama yapar, böylece çalışmanın son anlarındaki kilitlenme de raporlanır. */
void dedektor_son_tarama(void);

/* Program boyunca tespit edilen kilitlenme sayısı. */
int tespit_edilen_kilitlenme_sayisi(void);

#endif /* DEADLOCK_H */
