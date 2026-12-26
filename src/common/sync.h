#ifndef SYNC_H
#define SYNC_H

#include "common/config.h"
#include "common/logger.h"

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * İş parçacığının anlık çalışma durumu.
 * Bir sonraki aşamada kilitlenme (deadlock) tespiti ve performans metrikleri
 * doğrudan bu durum tablosunu okuyacaktır.
 */
typedef enum {
    DURUM_BASLAMADI = 0,
    DURUM_CALISIYOR,
    DURUM_UYUYOR,
    DURUM_KILIT_BEKLIYOR,
    DURUM_TAMPON_DOLU_BEKLIYOR,
    DURUM_TAMPON_BOS_BEKLIYOR,
    DURUM_BITTI
} IsParcacigiDurumu;

/* İş parçacığının bekleme nedeni */
typedef enum {
    BEKLEME_YOK = 0,
    BEKLEME_KILIT,
    BEKLEME_DOLU_TAMPON,
    BEKLEME_BOS_TAMPON
} BeklemeTuru;

/* Tek bir iş parçacığının izleme kaydı */
typedef struct {
    char id[MAKS_ISIM_UZUNLUGU];
    IsParcacigiDurumu durum;
    BeklemeTuru bekleme_turu;
    char beklenen_kaynak[MAKS_ISIM_UZUNLUGU];   /* Beklediği tampon/kilit adı */
    bool tutulan_kaynaklar[MAKS_TAMPON];        /* Halen tuttuğu kilit indeksleri */
    long durum_baslangic_ms;                    /* Son durum geçiş zamanı (ms) */
    long toplam_bloke_ms;                       /* Toplam kilit/tampon bekleme süresi */
    unsigned long kilit_bekleme_sayisi;
    unsigned long dolu_bekleme_sayisi;
    unsigned long bos_bekleme_sayisi;
} IsParcacigiIzleme;

/* Tüm iş parçacıklarının durumlarını tutan merkezi izleme yöneticisi */
typedef struct {
    pthread_mutex_t kilit;                      /* Yaprak kilit: logger/tampon çağırmaz */
    IsParcacigiIzleme kayitlar[MAKS_IS_PARCACIGI];
    size_t kayit_sayisi;
    char kaynak_adlari[MAKS_TAMPON][MAKS_ISIM_UZUNLUGU];
    size_t kaynak_sayisi;
    Logger *logger;
    bool kilit_hazir;
} IzlemeYoneticisi;

/*
 * İzleme yöneticisini yapılandırmadaki tampon ve iş parçacığı listesiyle başlatır.
 */
bool izleme_baslat(IzlemeYoneticisi *izleme,
                   const Yapilandirma *yap,
                   Logger *logger);

/*
 * İzleme yöneticisi kaynaklarını serbest bırakır.
 */
void izleme_kapat(IzlemeYoneticisi *izleme);

/*
 * İş parçacığının genel durumunu (çalışıyor, uyuyor, bitti) günceller.
 */
void sync_durum_guncelle(IzlemeYoneticisi *izleme,
                         int ip_indeks,
                         IsParcacigiDurumu yeni_durum);

/*
 * Merkezi mutex kilitleme sarmalayıcısı.
 * Bekleme ve sahiplik durumunu günceller, log kaydı üretir.
 */
void sync_kilit_al(IzlemeYoneticisi *izleme,
                   int ip_indeks,
                   pthread_mutex_t *kilit,
                   int kaynak_indeks,
                   const char *kaynak_adi);

/*
 * Merkezi mutex serbest bırakma sarmalayıcısı.
 * Sahiplik durumunu günceller, kilidi bırakır ve log kaydı üretir.
 */
void sync_kilit_birak(IzlemeYoneticisi *izleme,
                      int ip_indeks,
                      pthread_mutex_t *kilit,
                      int kaynak_indeks,
                      const char *kaynak_adi);

/*
 * Merkezi condition variable bekleme sarmalayıcısı.
 * Bekleme sırasında kilit bırakıldığı için sahiplik durumunu geçici olarak
 * kaldırır; uyandığında tekrar işaretler ve bekleme süresini kaydeder.
 */
void sync_kosul_bekle(IzlemeYoneticisi *izleme,
                      int ip_indeks,
                      pthread_cond_t *kosul,
                      pthread_mutex_t *kilit,
                      int kaynak_indeks,
                      const char *kaynak_adi,
                      BeklemeTuru bekleme_turu);

/*
 * Condition variable tekil sinyal gönderme sarmalayıcısı.
 */
void sync_sinyal_gonder(pthread_cond_t *kosul);

/*
 * Condition variable yayın (broadcast) gönderme sarmalayıcısı.
 */
void sync_yayin_gonder(pthread_cond_t *kosul);

/*
 * İş parçacığının izleme kaydının anlık kopyasını güvenli biçimde alır.
 * Bir sonraki aşamadaki deadlock tespit modülü bu arayüzü kullanacaktır.
 */
bool izleme_kaydi_al(IzlemeYoneticisi *izleme,
                     int ip_indeks,
                     IsParcacigiIzleme *kopya);

/*
 * İş parçacığı durumunu okunabilir Türkçe metne çevirir.
 */
const char *durum_metni(IsParcacigiDurumu durum);

#endif /* SYNC_H */
