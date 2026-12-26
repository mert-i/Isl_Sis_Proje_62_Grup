# İşletim Sistemleri Dersi Projesi (2026–2027 Güz)

Sakarya Üniversitesi Bilgisayar Mühendisliği Bölümü İşletim Sistemleri dersi kapsamında **C11 (`pthread`)** ile geliştirilen çoklu iş parçacıklı **üretici–tüketici**, **sınırlı tampon (bounded buffer) senkronizasyonu**, **kilitlenme (deadlock) tespiti/kurtarma** ve **performans analiz** simülatörüdür.

## Grup Üyeleri

| Ad Soyad | Öğrenci No |
| :--- | :--- |
| Mert İNCE | B231210012 |
| Eymen ÇALIŞKAN | B231210022 |

**GitHub Deposu:** https://github.com/mert-i/Isl_Sis_Proje_62_Grup

---

## Hedef Ortam ve Derleme

Hedef ortam **WSL Ubuntu (`gcc`, `make`, `pthread`)** olup POSIX tabanlı çağrılar kullanır (MinGW hedeflenmemiştir).

```bash
# Derleme (./sim çalıştırılabilir dosyasını üretir)
make

# Temizleme (build/, build_tsan/, sim, sim_tsan silinir)
make clean

# Otomatik test paketi (hatalı config, tutarlılık, deadlock ve TSan)
make test

# Tüm zorunlu deneyleri (60 sn) sırayla çalıştırıp results/ altına kaydeder
make deneyler

# Teslim zip paketini oluşturur (varsayılan öğrenci no: B231210022)
make teslim
# veya farklı öğrenci numarasıyla:
bash teslim_paketi.sh B231210012
```

---

## Çalıştırma ve Komut Satırı Seçenekleri

```text
Kullanım: ./sim [seçenekler] [yapilandirma_dosyasi]

Seçenekler:
  -v, --log-seviyesi <seviye>  0/sessiz, 1/normal (varsayılan), 2/detay
  -l, --log-dosya <yol|yok>    Log dosya yolu (varsayılan: logs/simulasyon_*.log)
  -c, --csv <yol>              Performans metriklerini CSV dosyasına kaydeder
  -h, --help                   Yardım mesajını gösterir
```

Örnek çalıştırmalar:

```bash
# Varsayılan configs/ornek.txt ile normal seviyede çalıştırma
./sim configs/ornek.txt

# Üretme, tüketme, bekleme ve tüm kilit alma/bırakma izleriyle (-v 2)
./sim -v 2 -l logs/ornek_detay.log configs/ornek.txt

# Sessiz logla deney çalıştırıp CSV metrik üretme
./sim -v 0 -l results/deney1.log -c results/deney1.csv configs/deney1.txt
```

### Log Seviyeleri
- **`0` (`sessiz`)**: Yalnızca sistem başlatma/kapanış, uyarı, hata ve `[DEADLOCK]` olayları.
- **`1` (`normal`, varsayılan)**: Yukarıdakilere ek olarak `[URET]`, `[TUKET]` ve `[BEKLE]` olayları.
- **`2` (`detay`)**: Yukarıdakilere ek olarak tüm `[KILIT]` olayları (`kilidini aldı`, `kilidini bıraktı`, `koşul beklemesinden uyandı`).

---

## Yapılandırma Dosyası Biçimi

Yapılandırma dosyaları `//` satır içi veya tam satır yorumlarını destekler:

- **Tampon tanımı:** `A[22]`, `B[12]` (pozitif tamsayı kapasite; bağlantı satırlarından önce tanımlanmalıdır).
- **Çalışma süresi:** `t:20` (saniye cinsinden pozitif tamsayı; deneylerde `t:60`).
- **İş parçacığı bağlantıları** (en az 3 iş parçacığı zorunludur):
  - Saf üretici: `P1>A`
  - Saf tüketici: `A>C1`
  - Tüketici–üretici (ara düğüm): `B>C3>A`
- **Zamanlamalar (ms):** `P1:2`, `C1:2` (verilmeyen iş parçacığı için varsayılan `10 ms` atanır ve `stderr`'a uyarı basılır; örn. `configs/ornek.txt` içindeki `C3`).
- **İsteğe bağlı kilitlenme deney anahtarları:** `kilit_testi:0|1` ve `kurtarma:0|1`.

---

## Deney Senaryoları

Zorunlu 5 deney (`t:60`) ve kurtarmalı Deney 3 çeşidi `configs/` altında tanımlıdır ve `bash deneyleri_calistir.sh` (`make deneyler`) ile çalıştırılır. Betik ayrıca `configs/ornek.txt` (1 sn) ve `configs/deney3.txt` (2 sn) için `-v 2` örnek olay loglarını (`results/ornek_olaylar.log`, `results/ornek_deadlock.log`) üretir.

| Deney | Yapılandırma | Üreticiler | Tüketiciler | Tamponlar | Amaç |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Deney 1: Düşük yük** | `configs/deney1.txt` | 2 × 10 ms | 2 × 10 ms | `A[6]` | Düşük çekişmede temel verim ve gecikme |
| **Deney 2: Yüksek yük** | `configs/deney2.txt` | 10 × 10 ms | 10 × 10 ms | `A[20]` | Çok iş parçacıklı yüksek çekişme ve verim |
| **Deney 3: Kilitlenme** | `configs/deney3.txt` | 4 × 10 ms | 5 × 10 ms | `A[5]`, `B[5]` | `kilit_testi:1`, `kurtarma:0` ile zıt kilit sıralı kilitlenme tespiti |
| **Deney 3 (Kurtarma)** | `configs/deney3_kurtarma.txt` | 4 × 10 ms | 5 × 10 ms | `A[5]`, `B[5]` | `kurtarma:1` ile adil kurban seçimi ve kilitlenme sıklığı |
| **Deney 4: Darboğaz** | `configs/deney4.txt` | 4 × 50 ms | 10 × 10 ms | `A[5]` | Yavaş üretici nedeniyle tüketici boşta bekleme analizi |
| **Deney 5: Döngüsel Bağımlılık** | `configs/deney5.txt` | 2 × 100 ms | 10 × 10 ms (2 `A->B`, 6 `B->A`, 2 `A`) | `A[5]`, `B[5]` | Çok aşamalı ara düğümlerle döngüsel veri akışı |

### Deney 3 (`configs/deney3.txt`) Dağılım Gerekçesi

- **Üreticiler (4 × 10 ms):** `P1, P2 -> A` ve `P3, P4 -> B` olacak şekilde iki tampon arasında dengeli paylaştırılmıştır.
- **Tüketiciler (5 × 10 ms):** `C1, C2, C5 <- A` ve `C3, C4 <- B` şeklinde dağıtılmıştır. Tek sayıda tüketici nedeniyle tam eşit bölünme mümkün olmadığından 3–2 dağılımı seçilmiştir.
- **Zıt kilit sırası (`kilit_testi:1`):** Birincil tamponu `A` olan 5 iş parçacığı (`P1, P2, C1, C2, C5`) `A -> B`, birincil tamponu `B` olan 4 iş parçacığı (`P3, P4, C3, C4`) ise `B -> A` sırasıyla kesilebilir kaynak kilidi alır. Bu 5–4 dağılım her iki tamponda da aktif üretim/tüketim sağlarken döngüsel bekleme olasılığını dengeli biçimde yüksek tutar.
- **`kurtarma` seçeneği:** Varsayılan `kurtarma:0` kilitlenmenin sabit olarak gözlemlenmesini sağlar; `kurtarma:1` yapıldığında kurban seçilerek kilitlenme kırılır ve `t:60` boyunca kilitlenme sıklığı (olay/dk) ölçülür.

---

## Mimari ve Tasarım Kararları

### Dizin Yapısı
- `src/main.c`: Argüman ayrıştırma, `SIGINT`/`SIGTERM` işleme, iş parçacığı yaşam döngüsü, özet ve tutarlılık doğrulaması (`üretilen == tüketilen + kalan`).
- `src/producer.c`, `src/consumer.c`: Saf üretici, saf tüketici ve tüketici–üretici (`B>C3>A`) döngüleri.
- `src/common/buffer.{h,c}`: Dairesel FIFO sınırlı tampon (`tampon_ekle`, `tampon_cikar`, `tampon_dolu_mu`, `tampon_bos_mu` ve kesilebilir kilit modu için `tampon_ekle_dene` / `tampon_cikar_dene`).
- `src/common/sync.{h,c}`: Merkezi izleme yöneticisi, mutex/koşul değişkeni sarmalayıcıları ve kesilebilir `KaynakKilidi`.
- `src/common/deadlock.{h,c}`: Arka plan izleyici iş parçacığı (50 ms tarama).
- `src/common/config.{h,c}`: Yapılandırma ayrıştırıcı ve sözdizimi/mantık doğrulayıcı.
- `src/common/logger.{h,c}`: Yaprak kilitli, milisaniye zaman damgalı iş parçacığı güvenli loglayıcı.
- `src/common/metrics.{h,c}`: `CLOCK_MONOTONIC` ve `getrusage` tabanlı metrik hesaplama ve CSV dışa aktarma.
- `src/common/utils.{h,c}`: `nanosleep()` tabanlı uyku, zaman ölçümü, metin/sayı ayrıştırma ve geri çekilme (backoff).

### `sleep()` Yerine `nanosleep()` Kullanım Gerekçesi
Ödev yönergesinde iş parçacığı zamanlaması kavramsal olarak `sleep()` biçiminde ifade edilse de, yapılandırma örnekleri ve tüm deneyler **milisaniye** düzeyindedir (`2 ms`, `3 ms`, `10 ms`, `50 ms`, `100 ms`). POSIX `sleep(unsigned int seconds)` yalnızca **tam saniye** alır ve milisaniye hassasiyeti sunamaz (`sleep(0)` hiç beklemez, `sleep(1)` ise 2 ms yerine 1000 ms bekler). Ayrıca `usleep()` POSIX.1-2008'de kaldırılmıştır. Bu nedenle [utils.c](src/common/utils.c) içinde POSIX.1b uyumlu `nanosleep()` kullanılmış, `EINTR` sinyal kesintisinde kalan süre döngüyle tamamlanmış ve `uyku_bekle_kontrol()` üzerinden en fazla 50 ms'lik dilimlerle kapanış bayrağı denetlenmiştir.

### Senkronizasyon ve Kilit Hiyerarşisi
- Her tampon kendi `pthread_mutex_t` kilidine ve iki koşul değişkenine (`dolu_degil`, `bos_degil`) sahiptir.
- Kilitlenme ve veri yarışı önlemek için katı bir kilit hiyerarşisi uygulanır: tampon/kaynak kilidi -> `izleme->kilit` (yaprak kilit) -> `logger->kilit` (yaprak kilit). İş parçacıkları uyurken (`nanosleep`) hiçbir kilit tutulmaz.

### Kilitlenme (Deadlock) Tespiti ve Adil Kurtarma
1. **Döngüsel Bekleme (Wait-for Graph DFS):** İzleyici tek kilit altında tutarlı bir anlık görüntü alır ve bekleyen–tutan kenarları üzerinde 3 renkli DFS ile yönlü döngü arar. Döngüdeki iş parçacıklarını, bloke durumlarını ve kaynak çekişmesini (`contention`) raporlar.
2. **Tampon Bekleme Kilitlenmesi (Sabit Nokta Analizi):** Dolu/boş tampondaki beklemelerde, ilerleyebilen iş parçacıklarından uyandırabileceği bekleyenlere doğru sabit nokta (fixed-point) yayılımı yapılır. Geçici yarışları elemek için `TAMPON_ONAY_ESIGI = 2` tarama doğrulanır ve aynı olay imza (`WFG:` / `TAMPON:`) ile tekilleştirilir.
3. **Kurtarma (`kurtarma:1`):** `kilit_testi:1` modunda kullanılan `KaynakKilidi`, `pthread_cond_timedwait` ile kesilebilir yapıdadır. Açlığı (starvation) önlemek için kurban seçiminde sırasıyla (a) en az kurban seçilmiş olma, (b) en kısa süredir bekleme ve (c) round-robin eşitlik bozma uygulanır; kurban ilk kilidini bırakıp üstel + rastgele (jitter) geri çekilme uygular.

### Temiz Kapanış Protokolü
Süre (`t`) dolduğunda veya `SIGINT`/`SIGTERM` alındığında sahte kilitlenme raporlanmaması için **önce** izleyici durdurulur (`kilitlenme_izleyici_durdur`), ardından `kapanis_istendi` atomik bayrağı kaldırılır, tüm tampon ve kaynak kilitlerinde `pthread_cond_broadcast` yapılır ve tüm iş parçacıkları `pthread_join` ile beklenir.

---

## Performans Metrikleri ve Formülleri

Tüm süre ölçümleri `CLOCK_MONOTONIC` (nanosaniye hassasiyetli vDSO saati) ile, CPU kullanımı ise `getrusage(RUSAGE_SELF)` ile alınır. İsteğe bağlı olarak `-c <yol>` / `--csv <yol>` seçeneğiyle CSV çıktısı kaydedilebilir.

| Metrik | Tanım | Formül |
| :--- | :--- | :--- |
| **Tampon Verimi** | İlgili tampondan saniyede çıkarılan öğe sayısı | $\text{Verim}_b = \frac{\text{çıkarılan}_b}{T_{\text{sn}}}$ (öğe/sn) |
| **Toplam Verim** | Tüm tamponlardan saniyede çıkarılan toplam öğe | $\text{Verim}_{\text{toplam}} = \frac{\sum_b \text{çıkarılan}_b}{T_{\text{sn}}}$ (öğe/sn) |
| **Saf Tüketici Verimi** | Yalnızca saf tüketicilerin (ara düğüm hariç) çıkış hızı | $\text{Verim}_{\text{saf}} = \frac{\sum_{c \in C} \text{tüketilen}_c}{T_{\text{sn}}}$ (öğe/sn) |
| **Ort. Öğe Tamponda Bekleme Süresi** | Bir öğenin tampona eklenmesi ile çıkarılması arasında geçen ortalama süre | $\bar{W}_{\text{tampon}} = \frac{\sum (t_{\text{çıkar}} - t_{\text{ekle}})}{N_{\text{çıkarılan}}}$ (ms) |
| **İş Parçacığı Bloke Süreleri** | Kilit, dolu tampon ve boş tampon beklemesinde ayrı ayrı geçirilen süre (**uyku süresi hariç**, kapanışta hâlâ bloke olanların süresi dahil) | $B_{\text{toplam}} = B_{\text{kilit}} + B_{\text{dolu}} + B_{\text{boş}}$ (ms) |
| **İşlem Başına Ort. Bekleme Süresi** | İş parçacığının tamamlanan her üretim/tüketim işlemi başına ortalama bloke süresi (uyku hariç; 0 işlemde `-` gösterilir) | $\bar{W}_{\text{işlem}} = \frac{B_{\text{kilit}} + B_{\text{dolu}} + B_{\text{boş}}}{N_{\text{üretilen}} + N_{\text{tüketilen}}}$ (ms) |
| **Kilitlenme Sayısı ve Sıklığı** | İzleyicinin tespit ettiği benzersiz kilitlenme adedi ve dakika başına sıklık | $S_{\text{kilitlenme}} = \frac{N_{\text{kilitlenme}} \times 60}{T_{\text{sn}}}$ (olay/dk) |
| **CPU Kullanımı** | Sürecin kullanıcı + çekirdek CPU süresi ve duvar süresine oranı (çok çekirdekte %100'ü aşabilir) | $T_{\text{cpu}} = T_{\text{user}} + T_{\text{sys}}$, $\text{CPU\%} = \frac{T_{\text{cpu}}}{T_{\text{sn}}} \times 100$ |

---

## Test ve Teslim Paketi

- **`make test` (`tests/test_calistir.sh`):** Hatalı yapılandırma/CLI testleri, `-v 2` tutarlılık ve olay logu testi, kurtarma kapalı/açık deadlock testleri ve ThreadSanitizer (`-fsanitize=thread`) ile kısa koşu testlerini yürütür.
- **`bash teslim_paketi.sh [ogrenci_no]` (`make teslim`):** `<ogrenci_no>/` kök klasörü altında `Makefile`, `README.md`, `src/`, `docs/REPORT.pdf`, `configs/` ve `results/` altındaki terminal çıktılarını içeren `<ogrenci_no>_teslim.zip` arşivini üretir. `docs/REPORT.pdf` bulunamazsa hata vererek işlemi durdurur.
