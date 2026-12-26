# İşletim Sistemleri Dersi Projesi (2026–2027 Güz)

Sakarya Üniversitesi Bilgisayar Mühendisliği Bölümü İşletim Sistemleri dersi kapsamında C (C11, `pthread`) ile geliştirilen çoklu iş parçacıklı üretici–tüketici, sınırlı tampon senkronizasyonu ve kilitlenme (deadlock) analiz projesidir.

## Grup Üyeleri

| Ad Soyad | Öğrenci No |
| :--- | :--- |
| Mert İNCE | B231210012 |
| Eymen ÇALIŞKAN | B231210022 |

## Deney 3 (`configs/deney3.txt`) Dağılım Gerekçesi

- **Üreticiler (4 × 10 ms):** `P1, P2 -> A` ve `P3, P4 -> B` olacak şekilde iki tampon arasında dengeli paylaştırılmıştır.
- **Tüketiciler (5 × 10 ms):** `C1, C2, C5 <- A` ve `C3, C4 <- B` şeklinde dağıtılmıştır. Tek sayıda tüketici nedeniyle tam eşit bölünme mümkün olmadığından 3–2 dağılımı seçilmiştir.
- **Zıt kilit sırası (`kilit_testi:1`):** Birincil tamponu `A` olan 5 iş parçacığı (`P1, P2, C1, C2, C5`) `A -> B`, birincil tamponu `B` olan 4 iş parçacığı (`P3, P4, C3, C4`) ise `B -> A` sırasıyla kesilebilir kaynak kilidi alır. Bu 5–4 dağılım her iki tamponda da aktif üretim/tüketim sağlarken döngüsel bekleme olasılığını dengeli biçimde yüksek tutar.
- **`kurtarma` seçeneği:** Varsayılan `kurtarma:0` kilitlenmenin sabit olarak gözlemlenmesini sağlar; `kurtarma:1` yapıldığında kurban seçilerek kilitlenme kırılır ve `t:60` boyunca kilitlenme sıklığı (olay/dk) ölçülür.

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
