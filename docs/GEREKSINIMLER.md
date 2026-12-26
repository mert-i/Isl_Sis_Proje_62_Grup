# İşletim Sistemleri Dersi Projesi — Gereksinimler ve Analiz

**Kurum:** Sakarya Üniversitesi — Bilgisayar Mühendisliği Bölümü  
**Ders:** 2026–2027 Güz İşletim Sistemleri Dersi Projesi  
**Ödev Veriliş Tarihi:** 04.12.2026  
**Teslim Tarihi:** 27.12.2026 23:59  
**Proje Ağırlığı:** Sınıf notunun %15'i

> **Sayfa Sırası (içerikten belirlenmiştir):**
> 1. `Ekran görüntüsü 2026-12-26 133259.png` — Başlık, Önemli Notlar, Projeye Genel Bakış (başlangıç)
> 2. `Ekran görüntüsü 2026-12-26 133314.png` — Projeye Genel Bakış (devam), Bölüm 1 (a, b, c, d başlangıç)
> 3. `Ekran görüntüsü 2026-12-26 133327.png` — Örnek yapılandırma kutusu, Bölüm 1.d (devam), 1.e, Bölüm 2.a, 2.b (başlık)
> 4. `Ekran görüntüsü 2026-12-26 133338.png` — Bölüm 2.b (devam), 2.c (Performans Analizi ve Deneyler tablosu)
> 5. `Ekran görüntüsü 2026-12-26 133346.png` — Bölüm 3 (Değerlendirme Ölçütleri), Bölüm 4 (Teslim Yapısı / Dizin Düzeni)

> **Not:** Ekran görüntüleri `docs/odev/` dizinine taşınmıştır (`.gitignore` ile hariç tutulur).

---

## 1. Genel ve İdari Gereksinimler

- Proje **C dili** ile kodlanmalıdır.
- Proje `make` komutuyla derlenebilmeli ve çalıştırılabilir dosya (executable) üretmelidir.
- Kaynak kodu modüler, okunabilir, hata yönetimi yapılmış ve **kapsamlı Türkçe açıklama satırlarıyla** belgelenmiş olmalıdır.
- Grup en az / en fazla **3 kişiden** oluşmalıdır.
- Kopya ödevler **0 (sıfır)** ile notlandırılır.
- Teslimat iki kanaldan/bileşenden oluşur:
  - **GitHub:** Grup temsilcisi tarafından yüklenir; proje klasör/depo adı grup adı olur; ders yürütücüleri ve yardımcılarına sadece okuma yetkisi verilir. Her grup üyesi **en az bir commit** atmalıdır (commit atmayan üye 0 alır).
  - **SABİS (.zip):** Aşağıdakileri içerir:
    - Kaynak kod dosyaları (`src/` altındaki tüm `.c` ve `.h` dosyaları)
    - Çalışan uygulamanın terminal çıktısı (ekran görüntüsü veya metin dosyası)
    - PDF formatında Teknik Rapor (`docs/REPORT.pdf`)

---

## 2. Teknik Rapor Gereksinimleri

- Uzunluk: **6 – 10 sayfa** arasında olmalıdır.
- Format: **PDF**, tüm grup üyelerinin adlarını içeren bir **kapak** sayfası bulunmalıdır.
- **Kesin Kısıt:** Teknik rapor **hiçbir kaynak kodu İÇERMEMELİDİR**.
- Zorunlu bölümler:
  1. Giriş
  2. Tasarım yaklaşımı
  3. Senkronizasyon tasarımı
  4. Kilitlenme (deadlock) tespit yöntemi
  5. Deneyler
  6. Performans değerlendirmesi
  7. Sonuç

---

## 3. İşlevsel Gereksinimler

### 3.1 Üretici – Tüketici Sistemi (1.a)
- Üretici (producer) ve tüketici (consumer) iş parçacıklarından oluşan eşzamanlı bir yapı kurulmalıdır.
- Üreticiler belirli aralıklarla **tamsayılar** üretir ve paylaşılan sınırlı tampona ekler.
- Tüketiciler tampondan veri alır, hesaplamayı simüle etmek için belirli bir süre bekler ve aldığı veriyi tampondan siler.
- Her iş parçacığının zamanlaması bekleme çağrısıyla (yönergede `sleep()` olarak geçmektedir) gerçekleştirilmelidir.
- Tampon **doluysa üretici beklemeli**, tampon **boşsa tüketici beklemelidir**; tüketiciler yalnızca tamponda veri varken çalışmalıdır.
- Yapılandırılmışsa bazı tüketici iş parçacıkları hem tüketici hem üretici gibi davranmalıdır (tükettiği veriyi işleyip başka bir tampona ekler; örn. `B>C3>A`).
- Üretici aralığı, tüketici süresi ve üretici–tüketici bağlantıları yapılandırılabilir olmalıdır.

### 3.2 Paylaşılan Tampon Sistemi (1.b)
- İş parçacıkları arasında veri aktarımını sağlayan **sınırlı tampon (bounded buffer)** yapısı gerçekleştirilmelidir.
- Tampon; **ekleme**, **çıkarma**, **dolu kontrolü** ve **boş kontrolü** işlemlerini desteklemelidir.

### 3.3 Senkronizasyon Mekanizması (1.c)
- **Mutex** veya **Semafor** araçlarından en az biri kullanılmalıdır.
- Karşılıklı dışlama (mutual exclusion), kritik bölge koruması ve yarış durumlarının (race condition) önlenmesi doğru biçimde sağlanmalıdır.

### 3.4 Kilitlenme (Deadlock) Tespit Mekanizması (1.d)
- Programın kilitlenme durumuyla karşılaşıp karşılaşmadığını tespit eden bir modül tasarlanmalıdır.
- Tespit edilen kilitlenme kullanıcıya gösterilmelidir.
- Tespit yöntemi şu durumları belirleyebilmelidir:
  - Döngüsel bekleme (circular wait)
  - Bloke olmuş iş parçacıkları
  - Kaynak çekişmesi (resource contention)
- **İsteğe bağlı:** Bekleme Grafiği (Wait-for Graph) veya Kaynak Tahsis Grafiği (Resource Allocation Graph).

### 3.5 Yapılandırma Ayrıştırıcısı (1.e, 2.a)
- Uygulama, yapılandırma dosyasından şu bilgileri okuyabilmelidir:
  - Tampon boyutları (ör. `A[22]`, `B[12]`)
  - Çalışma süresi saniye cinsinden (ör. `t:20`; deneylerde `t:60`)
  - İş parçacığı türleri ve bağlantıları (ör. `P1>A`, `A>C1`, `B>C3>A`)
  - İş parçacığı aralıkları ve süreleri milisaniye cinsinden (ör. `P1:2`, `C1:2`)
  - `//` ile başlayan veya satır sonuna eklenen yorum satırları
- Yapılandırmada **en az 3 iş parçacığı** bulunmalıdır.
- Örnek yapılandırma (yönergedeki kutu):

```text
A[22] //paylaşılan A tamponunun boyutu
B[12] //paylaşılan B tamponunun boyutu
t:20 //çalışma süresini (sn) belirler; uygulama 20 sn sonra sonlanır

P1>A //kimliği P1 olan üretici A bileşenini üretir
P2>A
P3>B //kimliği P3 olan üretici B bileşenini üretir
A>C1 //kimliği C1 olan tüketici A bileşenini tüketir
B>C2
B>C3>A //kimliği C3 olan tüketici B bileşenini tüketir
       //ve A bileşenini üretir

P1:2 //kimliği P1 olan üretici her 2 ms'de bir bileşen üretir
P2:3
P3:2
C1:2 //kimliği C1 olan tüketici her 2 ms'de bir bileşen tüketir
C2:3
```

---

## 4. Loglama ve Performans Analizi Gereksinimleri

### 4.1 Loglama Çıktısı (2.b)
Biçim özelleştirilebilir; ancak en az aşağıdaki olaylar loglanmalıdır:
- Üreticilerin öğe üretmesi
- Tüketicilerin öğe tüketmesi
- Senkronizasyon mekanizmaları (ör. `"İş parçacığı P1, R1 kilidini aldı ... İş parçacığı P1, R1 kilidini bıraktı"`)
- Kilitlenmeler (deadlock)

### 4.2 Performans Metrikleri (2.c)
Her deney **60 saniye (`t:60`)** sürmeli ve aşağıdaki metrikler ölçülmelidir:
- Verim (Throughput)
- Ortalama bekleme süreleri
- CPU kullanımı *(isteğe bağlı)*
- İş parçacığı bloke olma süreleri
- Kilitlenme sıklığı

### 4.3 Zorunlu Deney Senaryoları (2.c)

| Deney | Üreticiler | Tüketiciler | Tampon Boyutları | Ek Notlar |
| :--- | :--- | :--- | :--- | :--- |
| **Deney 1: Düşük yük** | 2 Üretici (10 ms) | 2 Tüketici (10 ms) | `A[6]` | — |
| **Deney 2: Yüksek yük** | 10 Üretici (10 ms) | 10 Tüketici (10 ms) | `A[20]` | — |
| **Deney 3: Kilitlenme** | 4 Üretici (10 ms) | 5 Tüketici (10 ms) | `A[5]`, `B[5]` | Kilitlenmeyi yapay olarak oluşturacak şekilde tasarlayın (ör. A ve B kilitlerini zıt sırada alma). |
| **Deney 4: Darboğaz** | 4 Üretici (50 ms) | 10 Tüketici (10 ms) | `A[5]` | — |
| **Deney 5: Döngüsel Bağımlılık** | 2 Üretici (100 ms) | 10 Tüketici (10 ms) | `A[5]`, `B[5]` | Tüm üreticiler A üretir; 2 tüketici A tüketip B üretir; 6 tüketici B tüketip A üretir; 2 tüketici A tüketir. |

---

## 5. Teslim Yapısı / Dizin Düzeni (Bölüm 4)

```text
ogrenci_no/
├── Makefile
├── README.md
├── src/
│   ├── consumer.c
│   ├── producer.c
│   ├── ...
│   └── common/
│       ├── utils.c
│       └── utils.h
└── docs/
    └── REPORT.pdf
```

*(Bu projede ayrıca `configs/` klasörü yapılandırma dosyalarını saklamak için eklenmektedir.)*

---

## 6. Değerlendirme Ölçütleri (Bölüm 3)

| Bileşen | Ağırlık |
| :--- | :---: |
| Doğru çoklu iş parçacığı kullanımı ve senkronizasyon doğruluğu | %40 |
| Kilitlenme analizi | %20 |
| Performans deneyleri | %15 |
| Kod kalitesi ve beklenen çıktılar | %15 |
| Rapor kalitesi | %10 |

Ek olarak kod okunabilirliği, modülerlik, hata yönetimi, Türkçe yorum satırları ve `Makefile` ile derlenebilirlik değerlendirilecektir.

---

## 7. Belirsiz veya Çelişkili Noktalar

1. **Örnekte `C3` zamanlamasının eksik olması:** Sayfa 3'teki kutuda `B>C3>A` tanımlanmış ancak `C3:<ms>` satırı verilmemiştir. Ayrıştırıcı, aralığı verilmeyen iş parçacığı için varsayılan bir değer atayıp uyarı mesajı basacaktır.
2. **`sleep()` ifadesi ile milisaniye (ms) süreleri arasındaki çelişki:** Bölüm 1.a'da zamanlamanın `sleep()` metodu ile yapılacağı yazarken, örnek yapılandırmada ve deney tablosunda süreler milisaniye (`2 ms`, `10 ms`, `50 ms`, `100 ms`) cinsindendir. POSIX `sleep()` yalnızca tam saniye alır; ms hassasiyeti için `nanosleep()` veya `usleep()` kullanılması gerekecektir.
3. **Çalışma süresi `t:20` vs `t:60`:** Örnek yapılandırmada `t:20` yer alırken, Bölüm 2.a notu ve Bölüm 2.c'de deneylerin 60 saniye (`t:60`) sürmesi gerektiği belirtilmiştir. Süre yapılandırma dosyasından okunacak; `configs/ornek.txt` içinde `t:20`, deney dosyalarında `t:60` kullanılacaktır.
4. **Kök klasör adı (`grup adı` vs `ogrenci_no/`):** Sayfa 1'de grup halinde (en az/en fazla 3 kişi) teslim ve GitHub'da proje adı olarak grup adı istenirken, Sayfa 5'teki dizin ağacında kök dizin adı `ogrenci_no/` olarak verilmiştir.
5. **SABİS `.zip` içeriğinin kapsamı:** Sayfa 1 yalnızca `src/` altındaki `.c`/`.h` dosyaları, terminal çıktısı ve PDF raporundan söz ederken, değerlendirmede `Makefile` ve `README.md` de beklenmektedir. Yapılandırma dosyalarının (`configs/`) zip'e dahil edilmesi gerekir.
6. **Tampon isimleri ve sayısı:** Bölüm 2.a "A ve B bileşenleri için tampon boyutu" derken, Bölüm 1.e genel olarak "Tampon boyutları" ifadesini kullanır. `A` ve `B` dışındaki tampon adlarının (ör. `C[10]`) desteklenip desteklenmeyeceği belirsizdir. Genel bir tampon dizisi tutmak esneklik sağlar.
7. **Birden fazla bağlantı satırı / çoklu giriş-çıkış:** Aynı iş parçacığının birden fazla satırda farklı tamponlara bağlanması (ör. `P1>A` ve `P1>B` ya da `A>C1` ve `B>C1`) geçerli sayılmalı mı belirtilmemiştir.
8. **Deney 3 (Kilitlenme) ayrıntılarının eksik olması:** Deney 3'te 4 üretici ve 5 tüketicinin A ve B tamponlarına tam olarak nasıl bağlanacağı ve "kilitlerin zıt sırada alınması" davranışının yapılandırma dosyasından mı yoksa ayrı bir bayrak/kod modundan mı tetikleneceği belirtilmemiştir.
9. **Kilitlenme tespiti sonrası davranış:** Kilitlenme tespit edildiğinde programın yalnızca raporlayıp devam mı edeceği, yoksa kilitlenmeyi kırıp güvenli biçimde mi sonlanacağı belirtilmemiştir. Ayrıca `t` süresi dolduğunda bloke durumdaki iş parçacıklarının temiz şekilde nasıl kapatılacağı (ör. `pthread_cancel` veya kapatma bayrağı + broadcast) net değildir.
10. **Üretilen tamsayı ve işleme kuralı:** Üreticinin tamsayı üretim kuralı (artan sayaç, rastgele sayı vb.) ve `B>C3>A` tipi iş parçacığının tükettiği veriyi olduğu gibi mi yoksa değiştirerek mi sonraki tampona yazacağı tanımlanmamıştır.
11. **"Kilitlenme sıklığı" metriğinin tanımı:** Tek bir 60 saniyelik koşuda kilitlenme sıklığının hangi birimle (toplam olay sayısı, birim zamanda sayı, toplam süreye oranı vb.) raporlanacağı açıkça tanımlanmamıştır.
12. **Terminal çıktısı dosyasının adı ve yeri:** Sayfa 1'de istenen "çalışan uygulamanın terminal çıktısı (ekran görüntüsü veya metin dosyası)" için dosya adı ve klasörü belirtilmemiştir.
13. **Teknik raporda "kaynak kodu içermemeli" sınırları:** Psödokod, yapılandırma dosyası örneği veya kısa terminal/log kesitlerinin bu yasağa dahil olup olmadığı net değildir.
14. **Ekran görüntülerinin bulunduğu klasör:** Başlangıçta doğrudan `docs/` dizininde bulunan PNG ekran görüntüleri `docs/odev/` klasörüne taşınmış ve `.gitignore` ile hariç tutulmuştur.
15. **İşletim sistemi / derleyici ortamı:** Hedef ortam WSL Ubuntu (`gcc`, `make`, `pthread`) olarak belirlenmiştir.
