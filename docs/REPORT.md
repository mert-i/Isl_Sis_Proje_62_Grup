# SAKARYA ÜNİVERSİTESİ — BİLGİSAYAR MÜHENDİSLİĞİ BÖLÜMÜ

## 2026–2027 Güz Dönemi İşletim Sistemleri Dersi Projesi — Teknik Rapor

**Proje Konusu:** Çoklu İş Parçacıklı Üretici–Tüketici Sistemi, Sınırlı Tampon Senkronizasyonu, Kilitlenme (Deadlock) Tespiti ve Performans Analizi

---

### Proje ve Grup Bilgileri

| Alan | Bilgi |
| :--- | :--- |
| **Kurum** | Sakarya Üniversitesi — Bilgisayar Mühendisliği Bölümü |
| **Ders** | İşletim Sistemleri (2026–2027 Güz) |
| **Grup Adı** | 62. Grup |
| **Grup Üyesi 1** | Mert İNCE — Öğrenci No: B231210012 |
| **Grup Üyesi 2** | Eymen ÇALIŞKAN — Öğrenci No: B231210022 |
| **Ödev Veriliş Tarihi** | 04.12.2026 |
| **Teslim Tarihi** | 27.12.2026 23:59 |
| **Hedef Çalışma Ortamı** | WSL Ubuntu (x86_64), GCC, GNU Make, POSIX İş Parçacıkları |

---

### Rapor İçeriği

1. Giriş
2. Tasarım Yaklaşımı
3. Senkronizasyon Tasarımı
4. Kilitlenme (Deadlock) Tespit Yöntemi
5. Deneyler
6. Performans Değerlendirmesi
7. Sonuç

---

## 1. Giriş

Modern işletim sistemlerinde ve çok çekirdekli işlemci mimarilerinde eşzamanlılık (concurrency), sistem kaynaklarının verimli kullanılabilmesi açısından temel bir gereksinimdir. Görev kuyruklama, veri hatları (data pipeline), iş sıralama ve paylaşılan kaynak yönetimi gibi gerçek dünya problemleri; birden fazla iş parçacığının (thread) aynı bellek alanı ve paylaşılan veri yapıları üzerinde güvenli biçimde koordinasyon kurmasını gerektirir. Ancak doğru senkronizasyon mekanizmaları kurulmadığında yarış durumları (race condition), veri tutarsızlıkları, kaynak açlığı (starvation) ve kilitlenme (deadlock) gibi ciddi sistem hataları ortaya çıkar.

Bu proje kapsamında; C programlama dili ve POSIX iş parçacıkları kütüphanesi kullanılarak yapılandırılabilir bir üretici–tüketici simülatörü geliştirilmiştir. Sistem, belirli zaman aralıklarıyla tamsayı öğeler üreten üretici iş parçacıklarından, bu öğeleri işleyip tüketen tüketici iş parçacıklarından ve bir tampondan aldığı öğeyi işleyip başka bir tampona aktaran tüketici–üretici (ara dönüştürücü) iş parçacıklarından oluşmaktadır. İş parçacıkları arasındaki veri aktarımı, kapasitesi sınırlı ortak tamponlar (bounded buffer) üzerinden sağlanmaktadır.

Projenin temel hedefleri beş ana başlıkta toplanmaktadır:

1. **Eşzamanlı Üretici–Tüketici Yapısı:** Tampon dolu olduğunda üreticilerin, boş olduğunda tüketicilerin uyutulduğu ve veri tutarlılığının korunduğu çok iş parçacıklı bir yürütme ortamı kurmak.
2. **Yapılandırılabilir Topoloji:** Tampon boyutlarının, çalışma süresinin, iş parçacığı bağlantılarının ve milisaniye düzeyindeki çalışma aralıklarının harici bir yapılandırma dosyasından okunabilmesini sağlamak.
3. **Kilitlenme Tespiti ve İzleme:** Çalışma zamanında döngüsel beklemeyi, bloke olmuş iş parçacıklarını ve kaynak çekişmesini tespit ederek kullanıcıya açık biçimde raporlayan bir izleme modülü tasarlamak; isteğe bağlı kurtarma moduyla kilitlenme sıklığını ölçmek.
4. **Ayrıntılı Olay Kaydı:** Üretim, tüketim, kilit alma/bırakma ve kilitlenme olaylarını zaman damgalı biçimde kayıt altına almak.
5. **Performans Analizi:** Ödev yönergesinde tanımlanan beş zorunlu 60 saniyelik deney senaryosu (ve kurtarmalı kilitlenme senaryosu) üzerinden verim, bekleme süresi, bloke süresi, kilitlenme sıklığı ve CPU kullanımı metriklerini ölçüp yorumlamak.

---

## 2. Tasarım Yaklaşımı

Sistemin sürdürülebilir, okunabilir ve hata yönetimine elverişli olması amacıyla katmanlı ve modüler bir yazılım mimarisi benimsenmiştir. Tüm işlevsel sorumluluklar birbirinden ayrılmış dokuz ana bileşen altında toplanmıştır:

- **Ana Yürütücü Modül:** Komut satırı seçeneklerini (log ayrıntı düzeyi, log dosya yolu, CSV çıktı yolu ve yardım) ayrıştırır; kesme sinyallerini yakalar; tamponları, iş parçacıklarını ve kilitlenme izleyicisini başlatır; çalışma süresi dolduğunda temiz kapanışı koordine eder ve simülasyon sonunda veri tutarlılığı doğrulamasını gerçekleştirir.
- **Üretici ve Tüketici İş Parçacığı Modülleri:** Saf üretici, saf tüketici ve tüketici–üretici (ara düğüm) işlevlerini yürütür. Ara düğümler bir tampondan öğe çıkardıktan sonra işleme süresini kilitsiz biçimde uyuyarak simüle eder ve ardından aynı öğeyi hedef tampona ekler.
- **Sınırlı Tampon Modülü:** Dairesel FIFO (ilk giren ilk çıkar) dizi yapısıyla tasarlanmış paylaşılan tamponları yönetir. Her tampon; ekleme, çıkarma, dolu kontrolü, boş kontrolü, bloklamayan (non-blocking) deneme işlemleri ve kuyrukta kalma süresi ölçümü için nanosaniye zaman damgası takibini destekler.
- **Yapılandırma Ayrıştırıcısı:** Yapılandırma dosyalarını satır satır okuyarak yorumları temizler; tampon tanımlarını, çalışma süresini, bağlantıları ve milisaniyelik aralıkları doğrular. Yönergedeki en az üç iş parçacığı kuralını denetler. Örnek yapılandırmada zamanlama satırı verilmeyen ara düğüm gibi durumlarda ise varsayılan olarak 10 ms atayıp standart hata akışına uyarı mesajı üretir.
- **Merkezi Senkronizasyon İzleme Modülü:** Tüm iş parçacıklarının anlık durumunu (çalışıyor, uyuyor, kilit bekliyor, dolu tampon bekliyor, boş tampon bekliyor, bitti), tuttuğu kaynakları, beklediği kaynakları ve bloke sürelerini tek bir merkezde tutar.
- **Kilitlenme Tespit Modülü:** Arka planda 50 ms aralıklarla tarama yaparak döngüsel kilit beklemelerini ve tampon kaynaklı beklemeleri analiz eder; kurtarma etkinse adil kurban seçimi uygular.
- **Loglama ve Performans Modülleri:** Zaman damgalı, düzey kontrollü (sessiz, normal, detay) kayıt üretir; yüksek çözünürlüklü monotonik saat ve süreç kaynak kullanım sayaçlarıyla metrik tabloları ile CSV raporları oluşturur.
- **Yardımcı Zamanlama ve Doğrulama Modülü:** Milisaniye hassasiyetinde uyku, metin/sayı doğrulama ve geri çekilme süresi hesaplama işlevlerini sağlar.

![Sistem Mimarisi, Kilit Hiyerarşisi ve İzleme Akışı](grafikler/mimari_akis.svg)

### Zamanlama ve Hassasiyet Tasarımı

Ödev metninde iş parçacıklarının bekleme çağrısı kavramsal olarak saniye tabanlı uyku çağrısı adıyla anılsa da, hem örnek yapılandırmada (2 ms ve 3 ms) hem de tüm deney senaryolarında (10 ms, 50 ms ve 100 ms) aralıklar milisaniye cinsindendir. Standart tam saniyelik uyku çağrısı milisaniye altını desteklemediğinden (sıfıra yuvarlandığında hiç beklemez, bire yuvarlandığında 500 kat fazla bekler), zamanlama birimi **nanosaniye çözünürlüklü POSIX uyku çağrısı** üzerine kurulmuştur. Sinyal kesintilerinde kalan süre döngü içinde tamamlanmakta; ayrıca uzun beklemeler en fazla 50 ms'lik dilimlere bölünerek kapanış bayrağı düzenli kontrol edilmektedir. Böylece çalışma süresi dolduğunda veya kesme sinyali geldiğinde iş parçacıkları gecikmeden temiz biçimde sonlanabilmektedir.

### Veri Bütünlüğü ve Tutarlılık Koruması

Simülasyon sonunda sistemin kayıp veya mükerrer öğe üretmediğini kanıtlamak için iki bağımsız korunum denklemi denetlenmektedir. Birincisi, her tampondaki toplam eklenen öğe sayısının çıkarılan ve kalan öğe toplamına eşit olmasıdır. İkincisi, tüm saf üreticilerin ürettiği toplam öğe sayısının; saf tüketicilerin tükettiği, tamponlarda kalan ve kapanış anında ara düğümlerin elinde bulunan öğelerin toplamına eşit olmasıdır. Yapılan tüm deneylerde ve testlerde tutarlılık sonucu hatasız biçimde doğrulanmıştır.

---

## 3. Senkronizasyon Tasarımı

Çoklu iş parçacıklı sistemlerde doğruluğun sağlanması, paylaşılan verilere erişimin karşılıklı dışlama (mutual exclusion) ile korunmasına ve bekleyen iş parçacıklarının etkin uyandırılmasına bağlıdır.

### Karşılıklı Dışlama ve Koşul Değişkenleri

Her sınırlı tampon bağımsız bir karşılıklı dışlama kilidine (mutex) ve iki ayrı koşul değişkenine (condition variable) sahiptir:

1. **Dolu Değil Koşulu:** Tampon kapasitesi dolduğunda üreticiler (veya hedef tampona yazmaya çalışan ara düğümler) tampon kilidini atomik olarak bırakarak bu koşul üzerinde beklemeye geçer. Bir tüketici tampondan öğe çıkardığında bu koşula sinyal göndererek bekleyen bir üreticiyi uyandırır.
2. **Boş Değil Koşulu:** Tampon boş olduğunda tüketiciler (veya girdi bekleyen ara düğümler) bu koşul üzerinde beklemeye geçer. Bir üretici tampona yeni öğe eklediğinde bu koşula sinyal göndererek bekleyen bir tüketiciyi uyandırır.

Koşul beklemelerinin tamamı döngü (while) içinde kontrol edilir; böylece sahte uyanmalar (spurious wakeup) ve birden çok iş parçacığının aynı anda uyandırıldığı yarış durumları güvenli biçimde elenir.

### Kilit Hiyerarşisi ve Yaprak Kilit Disiplini

Sistemde iç içe kilitlemeden kaynaklanan istenmeyen kilitlenmeleri ve veri yarışlarını önlemek için kesin bir kilit hiyerarşisi uygulanmıştır:

- **Birinci Düzey (Tampon veya Kesilebilir Kaynak Kilidi):** Yalnızca ilgili tamponun FIFO dizisine ve sayaçlarına erişirken ya da kilit testi senaryosunda kaynak sahipliği alınırken tutulur. İş parçacıkları üretim aralığını veya tüketim işleme süresini beklerken **hiçbir kilit tutmaz**.
- **İkinci Düzey (Merkezi İzleme Tablosu Kilidi — Yaprak Kilit):** Yalnızca iş parçacıklarının durum geçişlerini, tutulan/beklenen kaynak bitlerini ve nanosaniye bloke sayaçlarını güncellemek için kısa süreli alınır. Bu kilit tutulurken başka hiçbir tampon kilidi veya loglayıcı kilidi alınmaz.
- **Üçüncü Düzey (Loglayıcı Kilidi — Yaprak Kilit):** Çıktı satırlarının ekrana ve log dosyasına atomik ve bölünmeden yazılmasını sağlar; içindeyken başka hiçbir kilit talep edilmez.

Koşul değişkeni beklemesine girerken işletim sistemi çekirdeği tampon kilidini atomik biçimde bıraktığından, bekleme öncesinde izleme tablosundaki sahiplik işareti kaldırılır ve uyanma anında yeniden işaretlenir. Benzer biçimde, kilit bırakma işleminde de sahiplik işareti gerçek kilit açılmadan hemen önce temizlenir; böylece izleyici iki farklı iş parçacığının aynı anda aynı kilidi tuttuğu tutarsız bir anlık görüntü görmez.

### Ara Dönüştürücüler ve Temiz Kapanış Protokolü

Tüketici–üretici (ara dönüştürücü) iş parçacıkları girdi tamponundan öğeyi alıp kilidi bıraktıktan sonra işleme süresini kilitsiz uyuyarak geçirir ve ardından çıktı tamponunun kilidini alır. Bu iki aşamalı tasarım, normal çalışma modunda iki farklı tampon kilidinin aynı anda tutulmasını (tut-ve-bekle koşulunu) ortadan kaldırır.

Çalışma süresi dolduğunda veya kesme sinyali alındığında sistem şu sırayla kapatılır:
1. Kapanış sürecindeki zorunlu beklemelerin sahte kilitlenme olarak sayılmaması için **önce** arka plan kilitlenme izleyicisi durdurulur ve birleştirilir.
2. Paylaşılan atomik kapanış bayrağı etkinleştirilir.
3. Tüm tamponların kapanış bayrağı kilit altında işaretlenip hem dolu hem boş koşul değişkenlerine yayın (broadcast) gönderilir; kesilebilir kaynak kilitlerinde bekleyenler de yayınla uyandırılır.
4. Tüm işçi iş parçacıklarının temiz biçimde sonlanması beklenir ve ardından tüm senkronizasyon nesneleri ile bellek alanları serbest bırakılır.

---

## 4. Kilitlenme (Deadlock) Tespit Yöntemi

Kilitlenme analizi, ana iş parçacığından bağımsız çalışan bir arka plan izleyici iş parçacığı tarafından her **50 ms**'de bir gerçekleştirilir. İzleyici her tarama turunda önce izleme tablosunun tamamını tek kilit altında kopyalar, ardından her tamponun anlık doluluk ve işlem sayaçlarını alarak tutarlı bir sistem görüntüsü oluşturur. Analiz iki tamamlayıcı mekanizmayı birleştirir:

### 1. Döngüsel Kilit Beklemesi (Bekleme Grafiği Üzerinde DFS)

Her iş parçacığının bir düğüm olarak modellendiği yönlü bir Bekleme Grafiği (Wait-for Graph) kurulur. Bir düğüm kilit bekleme durumundaysa ve beklediği kaynağı tutan başka bir iş parçacığı varsa, bekleyenden tutana doğru yönlü bir kenar tanımlanır. Bu grafik üzerinde 3 renkli Derinlik Öncelikli Arama (DFS) yürütülür; aktif arama yolunda (gri düğümlerde) yeniden ziyaret edilen bir düğüm bulunduğunda yönlü döngü kesinleşir.

Döngü tespit edildiğinde izleyici şu bilgileri ayrıntılı olarak raporlar:
- Tespit numarası ve türü (döngüsel kaynak kilidi beklemesi).
- Tam döngü zinciri (örneğin hangi iş parçacığının hangi kaynağı beklerken diğerini bloke ettiği).
- O anda bloke durumdaki tüm iş parçacıkları, tuttukları kaynaklar, bekledikleri kaynaklar ve milisaniye cinsinden bekleme süreleri.
- Kaynak çekişmesi (resource contention) özeti: her kaynağın doluluğu, o kaynağı tutan iş parçacığı ve sırada bekleyen tüm iş parçacıkları.

### 2. Tampon Bekleme Kilitlenmesi (Sabit Nokta Analizi)

Döngüsel kaynak kilidi dışında, dolu veya boş tamponlarda karşılıklı kilitlenen kümeleri yakalamak için sabit nokta (fixed-point) yayılımı uygulanır. Başlangıçta çalışıyor, uyuyor veya kapanmakta olan iş parçacıkları ile beklemeye girdikten sonra karşı yönde tampon işlemi gerçekleşmiş (yani sinyali yolda olan) iş parçacıkları ilerleyebilir kabul edilir. Ardından döngüsel olarak, dolu tampondan tüketebilecek bir ilerleyebilir iş parçacığı varsa o tampondaki üreticiler; boş tampona üretebilecek bir ilerleyebilir iş parçacığı varsa o tampondaki tüketiciler ilerleyebilir kümesine eklenir. Yayılım tamamlandığında hâlâ ilerleyemeyen bekleyenler kilitlenme adayıdır. Geçici zamanlama kaymalarının yanlış pozitif üretmemesi için bu durumun ardışık **2 tarama** boyunca sürdüğü doğrulanır; ayrıca hem döngüsel hem tampon kilitlenmeleri katılımcı kimliği, durum ve nesil sayacından türetilen bir imzayla tekilleştirilerek aynı olayın yinelenerek sayılması önlenir.

### Kesilebilir Kaynak Kilidi ve Adil Kurban Seçimi

Deney 3'te kilitlenmenin yapay olarak oluşturulabilmesi ve kurtarma davranışının ölçülebilmesi için yapılandırmadan etkinleştirilen kesilebilir kaynak kilidi mekanizması tasarlanmıştır. Bu modda birincil tamponu A olan iş parçacıkları önce A sonra B kaynağını, birincil tamponu B olan iş parçacıkları ise önce B sonra A kaynağını alır. İki kilit alma adımı arasında zıt sıralı girişimlerin çakışmasını görünür kılmak için 2 ms'lik kısa bir çakışma penceresi bırakılır. Tamponun kendisi ise iki kilit de alındıktan sonra bloklamayan deneme işlemleriyle güncellenir.

Otomatik kurtarma etkinleştirildiğinde (`kurtarma:1`), izleyici döngüdeki iş parçacıkları arasından açlığı (starvation) önleyen üç aşamalı bir kuralla kurban seçer:
1. O ana kadar en az kez kurban seçilmiş iş parçacığına öncelik verilir.
2. Eşitlik halinde nanosaniye hassasiyetinde en kısa süredir bekleyen iş parçacığı seçilir.
3. Hâlâ eşitlik varsa sabit düşük/yüksek indeks yanlılığını önlemek için son kurban indeksinden sonraki ilk aday (round-robin) seçilir.

Kurban olarak işaretlenen iş parçacığı uyandırılır, tuttuğu ilk kilidi bırakır ve yeniden denemeden önce üstel olarak artan artı rastgele (jitter) bir geri çekilme süresi kadar kilitsiz bekler.

---

## 5. Deneyler

Ödev yönergesinin Performans Analizi bölümünde tanımlanan beş zorunlu deney senaryosu ve kurtarmalı Deney 3 çeşidi, her biri 60 saniye sürecek şekilde WSL Ubuntu ortamında çalıştırılmış ve sonuçlar `results/` dizini altına kaydedilmiştir. Örnek olay loglarının doğrulanması için ayrıca ayrıntılı iz düzeyinde (`-v 2`) kısa koşumlar gerçekleştirilmiştir.

### Örnek Log Olaylarının Doğrulanması

Yönerge Bölüm 2.b'de istenen üretme, tüketme, kilit alma, kilit bırakma ve kilitlenme olaylarının tümü gerçek simülasyon çıktılarında doğrulanmıştır:
- **Örnek Yapılandırma Ayrıntılı Logu (`ornek_olaylar.log`, 1,201 sn, `-v 2`):** 147 adet öğe üretme (`URET`), 119 adet öğe tüketme (`TUKET`), 49 adet tampon bekleme (`BEKLE`), 268 adet kilit alma, 268 adet kilit bırakma ve 49 adet koşul beklemesinden uyanma (`KILIT`) satırı kaydedilmiştir. Örnek yapılandırmada süresi belirtilmeyen ara dönüştürücü iş parçacığı için 10 ms varsayılan süre atanmış ve uyarı verilmiştir.
- **Kilitlenme Örnek Logu (`ornek_deadlock.log`, 2 sn, `-v 2`):** 4 adet kilit alma, 4 adet kilit bırakma ve 16 satırlık ayrıntılı kilitlenme (`DEADLOCK`) raporu (döngü zinciri, 9/9 bloke iş parçacığı listesi ve A/B kaynak çekişmesi) üretilmiştir.

### Deney Yapılandırmaları ve Deney 3 Dağılım Gerekçesi

| Deney | Yapılandırma | Süre | Üreticiler | Tüketiciler / Ara Düğümler | Tamponlar | Özel Ayarlar |
| :--- | :--- | :---: | :--- | :--- | :--- | :--- |
| **Deney 1: Düşük Yük** | `deney1` | 60 sn | 2 × 10 ms (`P1,P2 -> A`) | 2 × 10 ms (`A -> C1,C2`) | `A[6]` | Standart |
| **Deney 2: Yüksek Yük** | `deney2` | 60 sn | 10 × 10 ms (`P1..P10 -> A`) | 10 × 10 ms (`A -> C1..C10`) | `A[20]` | Standart |
| **Deney 3: Kilitlenme** | `deney3` | 60 sn | 4 × 10 ms (`P1,P2 -> A`; `P3,P4 -> B`) | 5 × 10 ms (`C1,C2,C5 <- A`; `C3,C4 <- B`) | `A[5]`, `B[5]` | Zıt kilit sırası açık, kurtarma kapalı |
| **Deney 3 (Kurtarmalı)** | `deney3_kurtarma` | 60 sn | 4 × 10 ms (`P1,P2 -> A`; `P3,P4 -> B`) | 5 × 10 ms (`C1,C2,C5 <- A`; `C3,C4 <- B`) | `A[5]`, `B[5]` | Zıt kilit sırası açık, kurtarma açık |
| **Deney 4: Darboğaz** | `deney4` | 60 sn | 4 × 50 ms (`P1..P4 -> A`) | 10 × 10 ms (`A -> C1..C10`) | `A[5]` | Yavaş üretim / hızlı tüketim |
| **Deney 5: Döngüsel Bağımlılık** | `deney5` | 60 sn | 2 × 100 ms (`P1,P2 -> A`) | 2 × 10 ms (`A->B`), 6 × 10 ms (`B->A`), 2 × 10 ms (`A->`) | `A[5]`, `B[5]` | Çok aşamalı döngüsel veri akışı |

Deney 3'te 4 üretici iki tampona eşit (2–2), 5 tüketici ise tek sayı nedeniyle A'ya 3 ve B'ye 2 olacak şekilde paylaştırılmıştır. Bu sayede A tarafında 5 iş parçacığı (`A -> B`), B tarafında 4 iş parçacığı (`B -> A`) sırasıyla kilit alarak her iki tamponda da aktif rekabet ve yüksek döngüsel bekleme olasılığı oluşturmaktadır.

### Tüm Deneylerin Karşılaştırmalı Ölçüm Özeti

Aşağıdaki tablodaki tüm sayısal değerler doğrudan `results/ozet.csv` ve deney çıktı dosyalarından alınmıştır:

| Deney | Ölçüm Süresi (sn) | Eklenen / Tüketilen / Kalan | Toplam Verim (öğe/sn) | Ort. Tampon Bekleme (ms) | Ort. İşlem Bekleme (ms) | Kilit Bloke (ms) | Boş Tampon Bloke (ms) | Toplam Bloke (ms) | Kilitlenme / Kurtarma | Kilitlenme Sıklığı (olay/dk) | CPU Süresi (sn) / % |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Deney 1** | 60,019 | 11.602 / 11.602 / 0 | 193,30 | 0,135 | 0,037 | 286,714 | 581,922 | 868,635 | 0 / 0 | 0,00 | 1,487 / %2,48 |
| **Deney 2** | 60,040 | 57.618 / 57.618 / 0 | 959,66 | 0,143 | 0,073 | 5.437,634 | 2.935,830 | 8.373,464 | 0 / 0 | 0,00 | 8,272 / %13,78 |
| **Deney 3** | 60,013 | 0 / 0 / 0 | 0,00 | 0,000 | — | 539.957,838 | 0,000 | 539.957,838 | 1 / 0 | 1,00 | 1,116 / %1,86 |
| **Deney 3 (Kurtarma)** | 60,091 | 57 / 55 / 2 | 0,92 | 5.142,482 | 4.501,106 | 504.123,890 | 0,000 | 504.123,890 | 653 / 653 | 652,01 | 2,963 / %4,93 |
| **Deney 4** | 60,020 | 4.748 / 4.748 / 0 | 79,11 | 0,195 | 58,014 | 208,441 | 550.691,646 | 550.900,087 | 0 / 0 | 0,00 | 1,209 / %2,01 |
| **Deney 5** | 60,052 | 3.564 / 3.564 / 0 | 59,35 | 0,177 | 78,959 | 124,945 | 562.691,945 | 562.816,891 | 0 / 0 | 0,00 | 0,902 / %1,50 |

*(Not: Tüm deneylerde dolu tampon bloke süresi `0,000 ms` olarak ölçülmüştür. Deney 5'te toplam 3.564 tampon çıkarımının 1.188'i saf tüketicilere aittir; saf tüketici verimi 19,78 öğe/sn'dir. Deney 3'te tamamlanan işlem olmadığı için işlem başına ortalama bekleme süresi tanımsızdır. Tüm deneylerde kapanış tutarlılık kontrolü kayıp/çift öğe olmadan `TUTARLI` sonucunu vermiştir.)*

---

## 6. Performans Değerlendirmesi

### Metrik Tanımları ve Ölçüm Yöntemi

Performans değerlendirmesinde nanosaniye çözünürlüklü monotonik sistem saati ve çekirdek süreç kaynak kullanımı sayaçları kullanılmıştır:
- **Tampon ve Toplam Verim:** Saniyede tamponlardan çıkarılan toplam öğe sayısıdır. Çok aşamalı Deney 5'te iç aktarımları ayırmak için ayrıca yalnızca saf tüketicilerin çıkış hızı (saf tüketici verimi) hesaplanmıştır.
- **Ortalama Öğenin Tamponda Kalış Süresi:** Bir öğenin tampona yazıldığı an ile tampondan okunduğu an arasındaki ortalama süredir.
- **İş Parçacığı Bloke ve İşlem Başına Ortalama Bekleme Süresi:** Uyku (uyuma/hesaplama) süreleri **hariç tutularak** kilit bekleme, dolu tampon bekleme ve boş tampon bekleme süreleri ayrı ayrı toplanmıştır; kapanışta hâlâ beklemede olan iş parçacıklarının kalan süreleri bitiş zamanına kadar dahil edilmiştir.
- **Kilitlenme Sıklığı:** Tespit edilen benzersiz kilitlenme sayısının dakika cinsinden ölçüm süresine oranıdır (olay/dk).
- **CPU Kullanımı:** Sürecin kullanıcı kipi (user) ve çekirdek kipi (sys) CPU süreleri toplamının duvar süresine oranıdır.

### Verim, Bloke Süreleri, CPU ve Kilitlenme Grafikleri

![Deneylere Göre Toplam Verim ve İşlenen Öğe Sayısı](grafikler/verim_karsilastirma.svg)

Deney 1'den Deney 2'ye geçildiğinde iş parçacığı sayısı 4'ten 20'ye (5 kat), tampon boyutu 6'dan 20'ye çıkarılmıştır. Toplam verim 193,30 öğe/sn'den 959,66 öğe/sn'ye (**4,96 kat**) yükselmiştir; yani 20 iş parçacıklı yüksek yük altında neredeyse doğrusal bir ölçeklenme elde edilmiştir. Kilit bloke süresi iş parçacığı sayısındaki artış nedeniyle 286,714 ms'den 5.437,634 ms'ye çıksa da, işlem başına ortalama bekleme süresi yalnızca 0,037 ms'den 0,073 ms'ye yükselmiştir.

![Toplam İş Parçacığı Bloke Süreleri ve İşlem Başına Ortalama Bekleme](grafikler/bloke_ve_bekleme.svg)

![CPU Kullanımı ve Kilitlenme Sıklığı Karşılaştırması](grafikler/cpu_ve_kilitlenme.svg)

CPU kullanımı incelendiğinde, Deney 2'de yüksek işlem hacmi (57.618 öğe) ve artan kilit/koşul değişkeni çağrıları nedeniyle en yüksek CPU oranı (**%13,78**, toplam 8,272 sn; 2,540 sn user + 5,732 sn sys) gözlenmiştir. Deney 1, 3, 4 ve 5'te iş parçacıkları zamanlarının büyük bölümünü ya nanosaniye uykuda ya da çekirdekte koşul değişkeni üzerinde pasif beklemede geçirdiğinden CPU kullanımı %1,50 ile %2,48 arasında düşük kalmıştır. Kurtarmalı Deney 3'te ise sürekli kilitlenme tespiti, kurban uyandırma yayınları ve loglama nedeniyle CPU kullanımı %4,93'e (2,963 sn; özellikle sys=2,497 sn) yükselmiştir.

---

### Deneylerden Elde Edilen Kritik Bulgular (Kod ve Veri Doğrulaması)

Aşağıdaki üç kritik bulgu hem simülasyon kaynak kodunun çalışma mantığından hem de `results/` altındaki deney verilerinden doğrudan doğrulanmıştır:

#### 1. Deney 4'te Darboğaz ve Sınır Kesinlikle Üretim Tarafındadır

Deney 4'te 4 üretici her 50 ms'de bir üretim yapacak şekilde yapılandırılmıştır; bu yapı kuramsal olarak saniyede en fazla `4 × (1000 / 50) = 80 öğe/sn` üretim hızı verir. Buna karşılık 10 tüketici 10 ms aralıkla saniyede 1.000 öğeye kadar tüketim kapasitesine sahiptir. Gerçek ölçüm verileri (`results/deney4_cikti.txt` ve `results/deney4.csv`) sınırın tamamen üretim tarafında olduğunu net biçimde göstermektedir:

- **Üreticiler tam kapasitede ve engelsiz çalışmıştır:** `P1, P2, P3, P4` iş parçacıklarının her biri 60,020 sn içinde tam **1.187 öğe** (toplam 4.748 öğe; **79,11 öğe/sn**) üretmiştir. Üreticilerin dolu tampon bekleme süresi **0,000 ms**, kilit bekleme süreleri ise 60 saniyede yalnızca 42,338–49,638 ms (işlem başına **0,036–0,042 ms**) olmuştur.
- **Tüketiciler zamanlarının %91,7'sini boş tamponda bekleyerek geçirmiştir:** `C1–C10` tüketicileri 472–477 arasında öğe tüketebilmiş, ancak her biri **55.047,327 – 55.099,234 ms** boyunca boş tampondan bloke olmuştur (toplam boş bloke: **550.691,646 ms**, işlem başına ortalama bekleme: **115,409 – 116,741 ms**).
- **Tampon neredeyse hiç dolmamıştır:** Öğenin tamponda kalış süresi ortalama **0,195 ms**'dir; üretilen her öğe, boşluk bekleyen tüketicilerden biri tarafından anında alınmıştır.

#### 2. Deney 5'te Döngüsel Bağımlılık Olmasına Rağmen Kilitlenme Oluşmamıştır

Deney 5 yapılandırmasında `A -> B` yönünde 2, `B -> A` yönünde 6 ara dönüştürücü bulunması mantıksal bir döngüsel veri akışı oluşturmaktadır; ancak `results/deney5_cikti.txt` dosyasına göre 1.189 izleyici taramasında **0 döngüsel kilit kilitlenmesi** ve **0 tampon bekleme kilitlenmesi** gözlenmiştir. Bunun kod ve veri düzeyinde iki açık nedeni vardır:

1. **Tut-ve-bekle (hold-and-wait) koşulunun bulunmaması:** Tüketici–üretici iş parçacığı tasarımında girdi tamponundan öğe çıkarılıp girdi tamponu kilidi tamamen bırakıldıktan sonra işleme uykusuna geçilir ve ancak uykudan sonra çıktı tamponunun kilidi alınır. Dolayısıyla hiçbir iş parçacığı aynı anda hem A hem B tamponunun kilidini tutarak döngüsel mutex beklemesine girmez.
2. **Doyuma ulaşmayan tampon akışı:** 2 üreticinin 100 ms aralığı sisteme yalnızca 1.188 saf öğe (`P1=594, P2=594`) beslerken, tampon A'yı boşaltan 2 ara düğüm (`C1, C2`, her biri 594 aktarım) ile 2 saf tüketici (`C9, C10`, her biri 594 tüketim) 10 ms aralıklarla çok daha hızlı çalışmaktadır. Tampon B'den geri beslenen 1.188 öğe (`C3–C8` her biri 198 öğe) ile birlikte tampon A toplam 2.376, tampon B ise 1.188 öğe işlemiştir. Dolu tampon beklemesi tüm iş parçacıkları için **0,000 ms** kalmış, buna karşılık ara düğümler ve saf tüketiciler toplam **562.691,945 ms** boş tamponda beklemiştir (`C3–C8` iş parçacıklarında ~57,92 sn, işlem başına ~146,3 ms). Ayrıca A üzerinde `C9` ve `C10` saf tüketicilerinin varlığı, olası bir tampon doluluğunda bile döngünün kilitlenmeden boşalmasını garanti etmektedir.

#### 3. Kurtarmalı Deney 3'te Verim Çok Düşük ve Tüketim Belirgin Biçimde Dengesizdir

![Deney 3 Kurtarma ve Deney 4 İş Parçacığı Detayları](grafikler/deney3_deney4_detay.svg)

Kurtarma kapalıyken (`deney3`), sistem ilk saniyenin içinde (`17:51:31.658`) kilitlenmiş, `C1` (A'yı tutup B'yi bekliyor) ile `C3` (B'yi tutup A'yı bekliyor) arasında oluşan döngü nedeniyle 9 iş parçacığının tamamı kalan 60 saniye boyunca bloke olmuştur (toplam **0 öğe**, 1 kilitlenme, 539.957,838 ms kilit bloke). Kurtarma açıldığında (`deney3_kurtarma`) sistem kilitlenmeleri kırabilmiş ancak iki önemli olgu ortaya çıkmıştır:

- **Neden verim yalnızca 0,92 öğe/sn'de kalmıştır?**
  60,091 saniyede **653 taramanın tamamında** kilitlenme tespit edilmiş ve **653 kez** kurban seçilmiştir (**652,01 olay/dk**). Buna rağmen toplam yalnızca **57 öğe** üretilmiş, **55 öğe** tüketilmiş ve 2 öğe A tamponunda kalmıştır (ortalama tamponda kalış **5.142,482 ms**, toplam kilit bloke **504.123,890 ms**). Kaynak koddan doğrulandığı üzere her iş parçacığı ilk kilidini aldıktan sonra zıt sıralı girişimlerin çakışması için 2 ms beklemektedir; bu pencere nedeniyle kurtarmadan hemen sonra iş parçacıkları tekrar zıt sırayla kilitlenmekte ve bir sonraki **50 ms**'lik izleyici taramasına kadar tüm küme yeniden donmaktadır. Her 50–90 ms'lik döngüde yalnızca kurbanın karşısındaki tek bir iş parçacığı iki kilidi alıp tek bir bloklamayan tampon denemesi yapabilmekte; üstelik kazanan bir tüketiciyse ve o anda tampon boşsa deneme başarısız dönerek sıfır tüketimle sonuçlanmaktadır.

- **Neden tüketici sayıları bu kadar dengesizdir (`C1=1`, `C5=3`, `C3=14`, `C2=18`, `C4=19`)?**
  `results/deney3_kurtarma.csv` verilerine göre A tamponundan tüketenler arasında `C1` yalnızca **1**, `C5` **3**, `C2` ise **18** öğe tüketmiştir (benzer biçimde üreticilerde `P2=6` iken `P1=18`, `P3=19`, `P4=14`). Bunun üç nedeni koddan doğrudan görülmektedir:
  1. **Tampon rekabeti asimetrisi:** A tamponunu 5 iş parçacığı (`P1, P2, C1, C2, C5`), B tamponunu ise 4 iş parçacığı (`P3, P4, C3, C4`) paylaşmaktadır; bu nedenle B tamponunda 33, A tamponunda 24 öğe üretilmiştir.
  2. **Yayın (broadcast) yarışı:** Kesilebilir kaynak kilidi bırakıldığında koşul değişkeni bekleyen tüm iş parçacıklarını aynı anda uyandırır; çekirdek zamanlayıcısı ve rastgele geri çekilme gecikmesi o an kilidi hangi iş parçacığının kapacağını belirler.
  3. **Bloklamayan denemenin boşa gitmesi ve kurban ölçütünün kapsamı:** Adil kurban seçimi yalnızca bir iş parçacığının kaç kez *kurban seçildiğini* dengeler; kilit kapma şansını veya kilit alındığında tamponda veri bulunup bulunmadığını dengelemez. Tamponu boş bulan `C1` (işlem başına **54.950,851 ms** bloke) ve `C5` (işlem başına **18.468,118 ms** bloke) gibi tüketiciler iki kilidi kazanabildikleri nadir anlarda dahi tampon boşsa öğe tüketemeden 10 ms uykuya geçmektedir.

---

## 7. Sonuç

Bu projede; çoklu iş parçacıklı üretici–tüketici, ara dönüştürücü, dairesel sınırlı tampon, kilit hiyerarşisi, Wait-for Graph DFS + sabit nokta tabanlı kilitlenme tespiti, adil kurban kurtarması ve yüksek hassasiyetli performans ölçüm altyapısı başarıyla geliştirilmiştir. Otomatik test paketinde hatalı yapılandırmalar, `-v 2` olay kayıtları, kurtarmalı/kurtarmasız kilitlenme senaryoları ve ThreadSanitizer doğrulaması başarıyla geçilmiştir.

60 saniyelik altı deney çalışması tüm sistemlerde veri bütünlüğünü (`TUTARLI`) korumuş ve önemli sistem davranışlarını ortaya koymuştur:

- Yüksek yük altında (20 iş parçacığı, Deney 2) ince taneli kilitleme ve koşul değişkeni sinyalleri sayesinde verim 4,96 kat artarak **959,66 öğe/sn**'ye ulaşmıştır.
- Darboğaz senaryosunda (Deney 4) sınırın **üretim hızında** (`79,11 öğe/sn`) olduğu, tüketicilerin sürenin %91,7'sini boş tampon bekleyerek geçirdiği kanıtlanmıştır.
- Döngüsel bağımlılık senaryosunda (Deney 5) tut-ve-bekle olmadan yapılan iki aşamalı tampon erişimi ve düşük üretim debisi nedeniyle kilitlenme oluşmadığı gözlenmiştir.
- Yapay kilitlenme senaryosunda (Deney 3) kurtarma olmadan sıfır ilerleme görülürken, kurtarma açıkken sistem 653 kilitlenmeyi başarıyla kırmış ancak 50 ms'lik tespit periyodu ve sürekli yeniden kilitlenme nedeniyle verim 0,92 öğe/sn düzeyinde kalmış ve yayın yarışı yüzünden tüketim dağılımı dengesizleşmiştir.

**Gelecek İyileştirme Önerileri:** Kurtarma senaryosunda verimi ve adaleti artırmak için (i) sabit 50 ms tarama yerine adaptif/erken tespit veya kilit sıralaması zorunluluğu (deadlock prevention), (ii) yayın yerine FIFO uyandırma kuyruğu ve (iii) tüketicinin kilit testi modunda yalnızca tampon boş değilken ikinci kilidi talep etmesi gibi iyileştirmeler uygulanabilir.
