#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stddef.h>

/* Yapılandırma sınır sabitleri */
#define MAKS_TAMPON          32
#define MAKS_IS_PARCACIGI    128
#define MAKS_ISIM_UZUNLUGU   32
#define MAKS_SATIR_UZUNLUGU  512

/* Yönergede en az 3 iş parçacığı tanımlanması zorunludur */
#define MIN_IS_PARCACIGI     3

/* Zamanlama aralığı verilmeyen iş parçacıkları için varsayılan süre (ms) */
#define VARSAYILAN_ARALIK_MS 10

/* İş parçacığı türleri */
typedef enum {
    TUR_URETICI = 0,         /* Yalnızca veri üretir (ör. P1>A) */
    TUR_TUKETICI,            /* Yalnızca veri tüketir (ör. A>C1) */
    TUR_TUKETICI_URETICI     /* Tüketir ve başka bir tampona üretir (ör. B>C3>A) */
} IsParcacigiTuru;

/* Paylaşılan tampon tanımı */
typedef struct {
    char ad[MAKS_ISIM_UZUNLUGU];
    int boyut;
} TamponBilgisi;

/* İş parçacığı tanımı */
typedef struct {
    char id[MAKS_ISIM_UZUNLUGU];
    IsParcacigiTuru tur;
    char girdi_tampon[MAKS_ISIM_UZUNLUGU];   /* Üreticilerde boş string */
    char cikti_tampon[MAKS_ISIM_UZUNLUGU];   /* Tüketicilerde boş string */
    int aralik_ms;                           /* Üretim/tüketim aralığı (ms) */
    bool aralik_verildi;                     /* Dosyada açıkça belirtildi mi? */
    bool varsayilan_aralik;                  /* Varsayılan süre atandı mı? */
} IsParcacigiBilgisi;

/* Ayrıştırılmış tüm yapılandırma verisi */
typedef struct {
    int calisma_suresi_sn;                   /* t:<sn> değeri */
    bool sure_verildi;
    bool kilit_testi_etkin;                  /* kilit_testi:1 (Deney 3) */
    bool kilit_testi_verildi;
    bool kurtarma_etkin;                     /* kurtarma:1 (otomatik kurban seçimi) */
    bool kurtarma_verildi;
    TamponBilgisi tamponlar[MAKS_TAMPON];
    size_t tampon_sayisi;
    IsParcacigiBilgisi is_parcaciklari[MAKS_IS_PARCACIGI];
    size_t is_parcacigi_sayisi;
} Yapilandirma;

/*
 * Yapılandırma yapısını başlangıç (boş) durumuna getirir.
 */
void yapilandirma_baslat(Yapilandirma *yap);

/*
 * Verilen dosyayı satır satır okuyarak yapılandırma yapısını doldurur.
 * Aralığı verilmeyen iş parçacıkları için VARSAYILAN_ARALIK_MS kullanılır ve
 * stderr üzerine uyarı yazdırılır.
 * Hata durumunda hata_mesaji tamponuna satır numarasıyla Türkçe açıklama
 * yazılır ve false döndürülür.
 */
bool yapilandirma_yukle(const char *dosya_yolu,
                        Yapilandirma *yap,
                        char *hata_mesaji,
                        size_t hata_boyut);

/*
 * Ayrıştırılan yapılandırma özetini okunabilir biçimde stdout'a yazdırır.
 */
void yapilandirma_yazdir(const Yapilandirma *yap);

/*
 * İş parçacığı türünü okunabilir Türkçe metne çevirir.
 */
const char *is_parcacigi_turu_metni(IsParcacigiTuru tur);

#endif /* CONFIG_H */
