#ifndef METRICS_H
#define METRICS_H

#include "common/buffer.h"
#include "common/config.h"
#include "common/deadlock.h"
#include "common/sync.h"
#include "common/task.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/resource.h>

/* Tampon bazlı performans metrikleri */
typedef struct {
    char ad[MAKS_ISIM_UZUNLUGU];
    int kapasite;
    unsigned long eklenen;
    unsigned long cikarilan;
    unsigned long kalan;
    double verim_oge_sn;                 /* Saniyede tüketilen öğe (çıkarılan/sn) */
    double ort_tampon_bekleme_ms;        /* Öğenin tamponda kaldığı ortalama süre */
    unsigned long oge_bekleme_sayisi;    /* Süre ölçümü yapılan öğe sayısı */
} TamponMetrik;

/* İş parçacığı bazlı performans metrikleri */
typedef struct {
    char id[MAKS_ISIM_UZUNLUGU];
    IsParcacigiTuru tur;
    unsigned long uretilen;
    unsigned long tuketilen;
    unsigned long elinde_oge;
    double kilit_bloke_ms;               /* Kilit bekleme süresi (uyku hariç) */
    double dolu_bloke_ms;                /* Dolu tampon bekleme süresi */
    double bos_bloke_ms;                 /* Boş tampon bekleme süresi */
    double toplam_bloke_ms;              /* Üç bloke kategorisinin toplamı */
    unsigned long islem_sayisi;          /* üretilen + tüketilen */
    double ort_islem_bekleme_ms;         /* İşlem başına ortalama bekleme süresi */
    unsigned long bekleme_olay_sayisi;   /* Kilit + dolu + boş bekleme adedi */
    bool islem_bekleme_var;              /* islem_sayisi > 0 ise true */
} IsParcacigiMetrik;

/* Tüm simülasyonun hesaplanmış performans özeti */
typedef struct {
    double sure_sn;

    TamponMetrik tamponlar[MAKS_TAMPON];
    size_t tampon_sayisi;

    IsParcacigiMetrik is_parcaciklari[MAKS_IS_PARCACIGI];
    size_t is_parcacigi_sayisi;

    unsigned long toplam_eklenen;
    unsigned long toplam_cikarilan;
    unsigned long toplam_kalan;
    unsigned long saf_tuketilen;
    double toplam_verim_oge_sn;          /* Toplam çıkarılan öğe / süre (sn) */
    double saf_verim_oge_sn;             /* Saf tüketicilerin çıkış hızı (öğe/sn) */

    double genel_ort_tampon_bekleme_ms;  /* Tüm öğelerin ortalama tamponda kalış süresi */
    double genel_ort_islem_bekleme_ms;   /* Tüm iş parçacıkları için işlem başına bekleme */
    bool genel_islem_bekleme_var;

    double toplam_kilit_bloke_ms;
    double toplam_dolu_bloke_ms;
    double toplam_bos_bloke_ms;
    double toplam_bloke_ms;

    unsigned long kilitlenme_sayisi;
    unsigned long dongusel_kilitlenme_sayisi;
    unsigned long tampon_kilitlenme_sayisi;
    unsigned long kurtarma_sayisi;
    double kilitlenme_siklik_dk;         /* Olay / dakika */

    double cpu_user_sn;                  /* Kullanıcı kipi CPU süresi (sn) */
    double cpu_sys_sn;                   /* Çekirdek kipi CPU süresi (sn) */
    double cpu_toplam_sn;                /* user + sys */
    double cpu_yuzde;                    /* (cpu_toplam_sn / sure_sn) * 100 */
} PerformansMetrikleri;

/*
 * Sürecin anlık CPU kullanımını getrusage(RUSAGE_SELF) ile okur.
 */
void metrik_cpu_al(struct rusage *hedef);

/*
 * Tüm simülasyon bittikten sonra (iş parçacıkları join edildikten sonra)
 * performans metriklerini hesaplar. Kapanış anında hâlâ bekleme durumunda
 * görünen bir iş parçacığı varsa kalan bloke süresi bitis_ns ile eklenir.
 */
void metrikleri_hesapla(PerformansMetrikleri *m,
                        const Yapilandirma *yap,
                        const SinirliTampon *tamponlar,
                        const IsParcacigiGorevi *gorevler,
                        IzlemeYoneticisi *izleme,
                        const KilitlenmeIzleyici *ki,
                        bool izleyici_hazir,
                        uint64_t baslangic_ns,
                        uint64_t bitis_ns,
                        const struct rusage *cpu_baslangic,
                        const struct rusage *cpu_bitis);

/*
 * Hesaplanan performans metriklerini stdout'a okunabilir tablolar halinde yazar.
 */
void metrikleri_yazdir(const PerformansMetrikleri *m);

/*
 * Hesaplanan performans metriklerini CSV biçiminde belirtilen dosyaya kaydeder.
 * Üst dizin yoksa oluşturmayı dener.
 */
bool metrikleri_csv_yaz(const PerformansMetrikleri *m,
                        const char *dosya_yolu,
                        char *hata_mesaji,
                        size_t hata_boyut);

#endif /* METRICS_H */
