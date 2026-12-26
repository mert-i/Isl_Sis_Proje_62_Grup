#ifndef BUFFER_H
#define BUFFER_H

#include "common/config.h"
#include "common/logger.h"
#include "common/sync.h"

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Kilitlenme izleyici için tamponun anlık durum görüntüsü */
typedef struct {
    int eleman_sayisi;
    int kapasite;
    unsigned long toplam_eklenen;
    unsigned long toplam_cikarilan;
    bool kapaniyor;
} TamponGoruntusu;

/* Paylaşılan FIFO sınırlı tampon (bounded buffer) yapısı */
typedef struct {
    int indeks;                         /* İzleme tablosundaki kaynak indeksi */
    char ad[MAKS_ISIM_UZUNLUGU];        /* Tampon adı (ör. A, B) */
    int *veriler;                       /* Dairesel FIFO tamsayı dizisi */
    uint64_t *ekleme_zamanlari_ns;      /* Öğe eklenme zamanı (CLOCK_MONOTONIC ns) */
    int kapasite;                       /* Maksimum eleman sayısı */
    int okuma_indeks;                   /* Sıradaki çıkarma konumu */
    int yazma_indeks;                   /* Sıradaki ekleme konumu */
    int eleman_sayisi;                  /* Tamponda anlık bulunan öğe sayısı */
    bool kapaniyor;                     /* Kapanış sinyali verildi mi? */
    unsigned long toplam_eklenen;       /* Tampona eklenen toplam öğe */
    unsigned long toplam_cikarilan;     /* Tampondan çıkarılan toplam öğe */
    uint64_t toplam_oge_bekleme_ns;     /* Çıkarılan öğelerin toplam kuyruk süresi */
    unsigned long oge_bekleme_sayisi;   /* Ölçüm alınan öğe sayısı */
    pthread_mutex_t kilit;              /* Karşılıklı dışlama kilidi */
    pthread_cond_t dolu_degil;          /* Üreticilerin beklediği koşul */
    pthread_cond_t bos_degil;           /* Tüketicilerin beklediği koşul */
    bool hazir;
} SinirliTampon;

/*
 * Sınırlı tamponu belirtilen ad ve kapasiteyle başlatır.
 */
bool tampon_baslat(SinirliTampon *tampon,
                   int indeks,
                   const char *ad,
                   int kapasite);

/*
 * Tamponun belleğini ve senkronizasyon nesnelerini serbest bırakır.
 */
void tampon_yok_et(SinirliTampon *tampon);

/*
 * Tamponun dolu olup olmadığını kilit altında kontrol eder.
 */
bool tampon_dolu_mu(SinirliTampon *tampon);

/*
 * Tamponun boş olup olmadığını kilit altında kontrol eder.
 */
bool tampon_bos_mu(SinirliTampon *tampon);

/*
 * Tamponda bulunan anlık öğe sayısını kilit altında döndürür.
 */
int tampon_mevcut_sayi(SinirliTampon *tampon);

/*
 * Tamponun anlık doluluk ve sayaç görüntüsünü kilit altında alır.
 */
bool tampon_goruntusu_al(SinirliTampon *tampon, TamponGoruntusu *goruntu);

/*
 * Tamponun FIFO sonuna bir tamsayı öğe ekler.
 * Tampon doluysa yer açılana kadar (veya kapanış gelene kadar) bekler.
 * Kapanış nedeniyle ekleme yapılamazsa false döndürür.
 */
bool tampon_ekle(SinirliTampon *tampon,
                 IzlemeYoneticisi *izleme,
                 int ip_indeks,
                 const char *ip_id,
                 Logger *logger,
                 int veri);

/*
 * Bloklamadan (non-blocking) ekleme dener.
 * Tampon doluysa veya kapanıyorsa beklemeden false döndürür.
 * kilit_testi:1 modunda dış kaynak kilitleri tutulurken güvenle kullanılır.
 */
bool tampon_ekle_dene(SinirliTampon *tampon,
                      const char *ip_id,
                      Logger *logger,
                      int veri);

/*
 * Tamponun FIFO başından bir tamsayı öğe çıkarır ve *veri adresine yazar.
 * Tampon boşsa öğe gelene kadar (veya kapanış gelene kadar) bekler.
 * Kapanış nedeniyle çıkarma yapılamazsa false döndürür.
 */
bool tampon_cikar(SinirliTampon *tampon,
                  IzlemeYoneticisi *izleme,
                  int ip_indeks,
                  const char *ip_id,
                  Logger *logger,
                  int *veri);

/*
 * Bloklamadan (non-blocking) çıkarma dener.
 * Tampon boşsa veya kapanıyorsa beklemeden false döndürür.
 * kilit_testi:1 modunda dış kaynak kilitleri tutulurken güvenle kullanılır.
 */
bool tampon_cikar_dene(SinirliTampon *tampon,
                       const char *ip_id,
                       Logger *logger,
                       int *veri);

/*
 * Kapanış bayrağını kilit altında işaretler ve dolu/boş tamponda bekleyen
 * tüm iş parçacıklarını broadcast ile uyandırır.
 */
void tampon_kapatma_uyandir(SinirliTampon *tampon);

#endif /* BUFFER_H */
