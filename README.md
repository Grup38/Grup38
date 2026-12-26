# Grup 38 – Çok İş Parçacıklı Üretici–Tüketici Sistemi ve Kilitlenme Tespiti

Sakarya Üniversitesi Bilgisayar Mühendisliği Bölümü, 2026–2027 Güz Dönemi İşletim Sistemleri dersi dönem projesi.

Bu proje, belirli sayıda üretici ve tüketici iş parçacığının sınırlı kapasiteli paylaşılan tamponlar üzerinden eşzamanlı çalıştığı bir sistemi C dili ve POSIX iş parçacıkları (pthreads) ile gerçekleştirir. Sistemin yapısı bir yapılandırma dosyasından okunur. Tamponlara erişim mutex ve koşul değişkenleriyle senkronize edilir. Ayrı bir dedektör iş parçacığı kilitlenmeleri (deadlock), bloke olmuş iş parçacıklarını ve kaynak çekişmesini tespit eder. Program sonunda verim, bekleme süreleri, bloke süreleri, kilitlenme sıklığı ve CPU kullanımını raporlar.

## Grup Üyeleri

|Ad Soyad|Öğrenci No|
|-|-|
|Nadide Akbas|G231210388|
|Sude Nur Temuçin|B241210108|
|Uğur Gökmen|B241210053|

## Gereksinimler

* Linux veya Windows üzerinde WSL (Ubuntu). Proje WSL 2 / Ubuntu üzerinde geliştirilip test edilmiştir.
* GCC, GNU Make ve bash (Ubuntu'da: `sudo apt install build-essential`)

Not: Kod, Linux/glibc'de bulunan `pthread_mutex_timedlock` ve `pthread_condattr_setclock` fonksiyonlarını kullanır. Bu nedenle macOS'ta derlenmez.

## Derleme

```
make
```

Çalıştırılabilir dosya proje ana klasöründe `uretici_tuketici` adıyla oluşur. Derleme çıktılarını silmek için `make clean` kullanılır.

## Çalıştırma

```
./uretici_tuketici [-q] <config_dosyasi>
```

Örnekler:

```
./uretici_tuketici config/ornek.cfg       # ayrıntılı log ile
./uretici_tuketici -q config/deney1.cfg   # sessiz mod
```

* **Ayrıntılı mod (varsayılan):** Her üretme, tüketme, kilit alma/bırakma ve bekleme olayı zaman damgasıyla loglanır.
* **Sessiz mod (`-q`):** Bu olaylar yazılmaz. Yalnızca dedektör raporları (kilitlenme, bloke iş parçacıkları, kaynak çekişmesi) ve en sondaki performans raporu yazılır. 60 saniyelik deneylerde ayrıntılı log on binlerce satıra ulaştığı ve ekrana yazma süresi ölçümleri etkilediği için performans deneyleri sessiz modda çalıştırılır.

## Deneylerin Çalıştırılması

```
make deneyler
```

Ödevdeki beş deney (her biri 60 saniye) sırayla, sessiz modda çalıştırılır. Çıktılar hem ekrana hem `ciktilar/` klasörüne yazılır. Kilitlenme olaylarının ayrıntılı görülebilmesi için Deney 3 ayrıca ayrıntılı logla bir kez daha çalıştırılır. Toplam süre yaklaşık 6 dakikadır.

|Çıktı dosyası|İçerik|
|-|-|
|`ciktilar/deney1.txt`|Deney 1 – Düşük yük|
|`ciktilar/deney2.txt`|Deney 2 – Yüksek yük|
|`ciktilar/deney3.txt`|Deney 3 – Kilitlenme|
|`ciktilar/deney3_ayrintili.txt`|Deney 3 – ayrıntılı log (kilit olayları ve kilitlenme raporları)|
|`ciktilar/deney4.txt`|Deney 4 – Darboğaz|
|`ciktilar/deney5.txt`|Deney 5 – Döngüsel bağımlılık|

## Yapılandırma Dosyası

Her satır bir tanım içerir. `//` sonrası yorum olarak kabul edilir.

|Satır|Anlamı|
|-|-|
|`A[22]`|A adında, 22 öğe kapasiteli tampon|
|`t:20`|Program 20 saniye çalışır|
|`P1>A`|P1 üreticisi A tamponuna yazar|
|`A>C1`|C1 tüketicisi A tamponundan okur|
|`B>C3>A`|C3, B tamponundan okur ve öğeyi A tamponuna aktarır|
|`P1:2`|P1 her 2 ms'de bir çalışır|
|`deadlock:1`|Kilitlenme deneyi modu (aşağıya bakınız)|

Kurallar: Tamponlar, kendilerini kullanan bağlantı satırlarından önce tanımlanmalıdır. Yapılandırmada en az 3 iş parçacığı, en az bir üretici ve bir tüketici bulunmalıdır. Okunan her tampona yazan en az bir iş parçacığı olmalıdır. Hatalı satırlar satır numarasıyla birlikte raporlanır ve program çalışmaz.

### Kilitlenme modu (`deadlock:1`)

Bu satır ödevdeki örnek biçimde bulunmayan, Deney 3 için eklenmiş bir seçenektir. Varsayılan durumda (satır yoksa veya `deadlock:0`) her iş parçacığı aynı anda yalnızca bir tamponun kilidini tutar; bu nedenle mutex kaynaklı kilitlenme oluşmaz. `deadlock:1` açıkken bir tampondan diğerine öğe aktaran tüketiciler (örneğin `A>C1>B`) iki tamponun kilidini iç içe alır. Deney 3'te C1 önce A sonra B kilidini, C2 önce B sonra A kilidini alır. Bu ters sıra kilitlenmeyi yapay olarak oluşturur; dedektör bunu tespit eder ve bir kurban seçerek çözer.

## Teknik Rapor

Tasarım, senkronizasyon, kilitlenme tespit yöntemi, deneyler ve performans değerlendirmesi `docs/REPORT.pdf` dosyasındadır.


## Proje Yapısı

```
Grup38/
├── Makefile              Derleme ve deney hedefleri (make, make deneyler, make clean)
├── README.md
├── config/               Yapılandırma dosyaları
│   ├── ornek.cfg         Ödevdeki örnek yapılandırma
│   ├── test.cfg          Gözle izlenebilen yavaş test (5 sn)
│   └── deney1-5.cfg      Ödevdeki beş deney
├── ciktilar/             Deneylerin terminal çıktıları
├── docs/
│   └── REPORT.pdf        Teknik rapor
└── src/
    ├── main.c            Program akışı: config okuma, thread başlatma, kapanış, rapor
    ├── config.c/.h       Yapılandırma dosyası ayrıştırıcısı ve doğrulaması
    ├── buffer.c/.h       Sınırlı tampon (dairesel kuyruk, mutex, koşul değişkenleri)
    ├── producer.c        Üretici iş parçacığı
    ├── consumer.c        Tüketici iş parçacığı (aktaran tüketiciler dahil)
    ├── isci.h            Üretici ve tüketicilerin ortak görev bilgisi
    ├── kilit.c/.h        İzlenen kilit: kilit loglama ve "kim neyi bekliyor" kayıt tablosu
    ├── deadlock.c/.h     Kilitlenme dedektörü (bekleme grafiği + tampon kilitlenmesi)
    ├── metrik.c/.h       Performans raporu
    └── common/
        └── utils.c/.h    Loglama, milisaniyelik uyku, zaman ve CPU ölçümü
```

## Ölçülen Metrikler

| Metrik | Açıklama |
| --- | --- |
| Verim | Saniyedeki toplam tüketim işlemi (aktarımlar dahil) |
| Nihai verim | Saniyede sistemden çıkan öğe sayısı |
| Ortalama bekleme süresi | Bir öğenin tampona konmasıyla alınması arasındaki ortalama süre |
| Bloke olma süresi | Her iş parçacığının kilit veya dolu/boş tampon bekleyerek geçirdiği süre |
| Kilitlenme sayısı ve sıklığı | Dedektörün tespit ettiği kilitlenmeler, dakika başına |
| CPU kullanımı | Kullanılan işlemci süresinin gerçek süreye oranı (tek çekirdeğe göre) |
| Öğe dengesi | Üretilen = sistemden çıkan + tamponlarda kalan + kapanışta yolda kalan |

## Notlar

- Ödevde zamanlamanın `sleep()` ile yapılması istenmektedir. `sleep()` yalnızca tam saniye hassasiyetinde çalıştığı ve program kapanırken kontrollü biçimde uyandırmaya uygun olmadığı için aynı görevi gören, milisaniye hassasiyetinde ve program kapanırken hemen uyandırılabilen bir uyku fonksiyonu (`ms_uyu`) kullanılmıştır.
- Kilitlenme dedektörü 200 ms'de bir tarama yapar. Tampon kaynaklı kilitlenmeler, yanlış alarmı önlemek için ilgili iş parçacıklarının tamamı en az 500 ms beklediğinde raporlanır.
- Kilit çekişme oranı iş parçacıklarının zamanlamasına bağlı olduğundan farklı bilgisayarlarda farklı çıkabilir.
