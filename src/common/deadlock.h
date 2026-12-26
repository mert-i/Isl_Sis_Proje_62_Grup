#ifndef DEADLOCK_H
#define DEADLOCK_H

#include "common/buffer.h"
#include "common/config.h"
#include "common/logger.h"
#include "common/sync.h"

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>

/* Varsayılan izleyici tarama aralığı ve tampon kilitlenmesi onay eşiği */
#define VARSAYILAN_TARAMA_MS   50
#define TAMPON_ONAY_ESIGI      2

/* Tespit edilen kilitlenme türü */
typedef enum {
    KILITLENME_YOK = 0,
    KILITLENME_DONGUSEL_KILIT,    /* Wait-for graph üzerinde DFS döngüsü */
    KILITLENME_TAMPON_BEKLEME     /* Dolu/boş tampon bekleme kapanması */
} KilitlenmeTuru;

/* Arka planda çalışan kilitlenme (deadlock) tespit izleyicisi */
typedef struct {
    pthread_t is_parcacigi;
    pthread_mutex_t durdur_kilit;
    pthread_cond_t durdur_kosul;
    bool durdur_istendi;
    bool calisiyor;

    const Yapilandirma *yap;
    IzlemeYoneticisi *izleme;
    SinirliTampon *tamponlar;
    size_t tampon_sayisi;
    KaynakKilidi *kaynak_kilitleri;    /* kilit_testi:0 ise NULL */
    Logger *logger;

    bool kurtarma_etkin;
    int tarama_araligi_ms;
    int onay_esigi;

    /* Aynı kilitlenme olayının birden fazla sayılmasını önleyen imzalar */
    bool aktif_dongu_var;
    char aktif_dongu_imza[1024];

    bool aktif_tampon_var;
    char aktif_tampon_imza[1024];
    int tampon_onay_sayaci;
    char beklenen_tampon_imza[1024];

    /* Özet metrikleri (izleyici durdurulduktan sonra ana iş parçacığı okur) */
    unsigned long tarama_sayisi;
    unsigned long dongusel_kilitlenme_sayisi;
    unsigned long tampon_kilitlenme_sayisi;
    unsigned long toplam_kilitlenme_sayisi;
    unsigned long kurtarma_sayisi;
    int son_kurban_indeks;             /* Adil eşitlik bozucu (round-robin) */
    size_t maks_bloke_is_parcacigi;
} KilitlenmeIzleyici;

/*
 * Kilitlenme tespit izleyicisini başlatır ve arka plan iş parçacığını oluşturur.
 */
bool kilitlenme_izleyici_baslat(KilitlenmeIzleyici *ki,
                                const Yapilandirma *yap,
                                IzlemeYoneticisi *izleme,
                                SinirliTampon *tamponlar,
                                size_t tampon_sayisi,
                                KaynakKilidi *kaynak_kilitleri,
                                Logger *logger,
                                bool kurtarma_etkin,
                                int tarama_araligi_ms);

/*
 * İzleyici iş parçacığını anında uyandırıp temiz şekilde durdurur (join eder).
 * Kapanış sırasında işçi iş parçacıklarından ÖNCE çağrılmalıdır.
 */
void kilitlenme_izleyici_durdur(KilitlenmeIzleyici *ki);

/*
 * Kilitlenme analizi özet tablosunu ekrana yazdırır.
 */
void kilitlenme_ozeti_yazdir(const KilitlenmeIzleyici *ki, double sure_sn);

#endif /* DEADLOCK_H */
