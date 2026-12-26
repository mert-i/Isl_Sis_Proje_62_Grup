#ifndef SYNC_H
#define SYNC_H

#include "common/config.h"
#include "common/logger.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * İş parçacığının anlık çalışma durumu.
 * Kilitlenme (deadlock) tespit modülü bu durum tablosunu anlık görüntü
 * olarak okuyarak döngüsel bekleme ve tampon kilitlenmelerini analiz eder.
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

/* Kesilebilir kaynak kilidi alma sonucu */
typedef enum {
    KILIT_ALINDI = 0,    /* Kilit başarıyla alındı */
    KILIT_KAPANIS,       /* Beklerken kapanış sinyali geldi */
    KILIT_KURBAN         /* Deadlock kurtarma için kurban seçildi */
} KilitSonuc;

/*
 * Kesilebilir kaynak kilidi (Deney 3 / kilit_testi:1 için).
 * Standart pthread_mutex_lock yerine condition variable + timedwait kullanır;
 * böylece hem temiz kapanışta hem de kurban seçiminde asılı kalmadan uyanır.
 */
typedef struct {
    int indeks;
    char ad[MAKS_ISIM_UZUNLUGU];
    pthread_mutex_t ic_kilit;    /* Yalnızca iç durumu korumak için kısa süreli */
    pthread_cond_t musait;
    bool kilitli;
    int sahip_ip_indeks;
    bool kapaniyor;
    bool hazir;
} KaynakKilidi;

/* Tek bir iş parçacığının izleme kaydı */
typedef struct {
    char id[MAKS_ISIM_UZUNLUGU];
    IsParcacigiDurumu durum;
    BeklemeTuru bekleme_turu;
    char beklenen_kaynak[MAKS_ISIM_UZUNLUGU];   /* Beklediği tampon/kilit adı */
    int beklenen_kaynak_indeks;                 /* Beklediği kaynak indeksi (-1: yok) */
    bool tutulan_kaynaklar[MAKS_TAMPON];        /* Halen tuttuğu kilit indeksleri */
    unsigned long bekleme_buffer_nesli;         /* Beklemeye girişteki eklenen/çıkarılan */
    unsigned long durum_nesil;                  /* Her durum değişiminde artan sayaç */
    long durum_baslangic_ms;                    /* Son durum geçiş zamanı (ms) */
    uint64_t durum_baslangic_ns;                /* Son durum geçiş zamanı (ns) */
    long toplam_bloke_ms;                       /* Toplam kilit/tampon bekleme süresi */
    uint64_t kilit_bloke_ns;                    /* Kilit bekleme toplamı (ns, uyku hariç) */
    uint64_t dolu_bloke_ns;                     /* Dolu tampon bekleme toplamı (ns) */
    uint64_t bos_bloke_ns;                      /* Boş tampon bekleme toplamı (ns) */
    unsigned long kilit_bekleme_sayisi;
    unsigned long dolu_bekleme_sayisi;
    unsigned long bos_bekleme_sayisi;
    unsigned long kurban_sayisi;                /* Kurtarmada kaç kez kurban seçildi */
    bool kurban_istendi;                        /* Kurtarma için kurban işareti */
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
 * Kesilebilir kaynak kilidini başlatır ve yok eder.
 */
bool kaynak_kilidi_baslat(KaynakKilidi *rk, int indeks, const char *ad);
void kaynak_kilidi_yok_et(KaynakKilidi *rk);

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
 * Kesilebilir kaynak kilidini alma sarmalayıcısı (Deney 3 / kilit_testi:1).
 * Kapanış veya kurtarma kurbanı seçiminde beklemeden çıkar.
 */
KilitSonuc sync_kaynak_kilit_al(IzlemeYoneticisi *izleme,
                                int ip_indeks,
                                KaynakKilidi *rk,
                                atomic_bool *kapanis_istendi);

/*
 * Kesilebilir kaynak kilidini serbest bırakma sarmalayıcısı.
 */
void sync_kaynak_kilit_birak(IzlemeYoneticisi *izleme,
                             int ip_indeks,
                             KaynakKilidi *rk);

/*
 * Kurtarma için belirtilen iş parçacığını kurban olarak işaretler.
 */
void sync_kurban_isaretle(IzlemeYoneticisi *izleme, int ip_indeks);

/*
 * Kaynak kilidinde bekleyen iş parçacıklarını uyandırır (kurban kurtarması).
 */
void sync_kaynak_kilit_uyandir(KaynakKilidi *rk);

/*
 * Kapanışta kaynak kilidinde bekleyen tüm iş parçacıklarını kalıcı olarak uyandırır.
 */
void sync_kaynak_kilit_kapatma_uyandir(KaynakKilidi *rk);

/*
 * Merkezi condition variable bekleme sarmalayıcısı.
 * bekleme_buffer_nesli: dolu beklemesinde tamponun toplam_cikarilan değeri,
 * boş beklemesinde toplam_eklenen değeri (uçuş halindeki sinyalleri ayırt eder).
 */
void sync_kosul_bekle(IzlemeYoneticisi *izleme,
                      int ip_indeks,
                      pthread_cond_t *kosul,
                      pthread_mutex_t *kilit,
                      int kaynak_indeks,
                      const char *kaynak_adi,
                      BeklemeTuru bekleme_turu,
                      unsigned long bekleme_buffer_nesli);

/*
 * Condition variable tekil sinyal gönderme sarmalayıcısı.
 */
void sync_sinyal_gonder(pthread_cond_t *kosul);

/*
 * Condition variable yayın (broadcast) gönderme sarmalayıcısı.
 */
void sync_yayin_gonder(pthread_cond_t *kosul);

/*
 * Tek bir iş parçacığının izleme kaydının anlık kopyasını güvenli biçimde alır.
 */
bool izleme_kaydi_al(IzlemeYoneticisi *izleme,
                     int ip_indeks,
                     IsParcacigiIzleme *kopya);

/*
 * Tüm iş parçacığı izleme kayıtlarını tek kilit altında tutarlı bir
 * anlık görüntü olarak kopyalar.
 */
bool izleme_tum_kayitlari_al(IzlemeYoneticisi *izleme,
                             IsParcacigiIzleme *hedef_kayitlar,
                             size_t *kayit_sayisi,
                             char kaynak_adlari[MAKS_TAMPON][MAKS_ISIM_UZUNLUGU],
                             size_t *kaynak_sayisi);

/*
 * İş parçacığı durumunu okunabilir Türkçe metne çevirir.
 */
const char *durum_metni(IsParcacigiDurumu durum);

#endif /* SYNC_H */
