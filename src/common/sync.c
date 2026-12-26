#define _POSIX_C_SOURCE 200809L

#include "common/sync.h"
#include "common/utils.h"

#include <errno.h>
#include <string.h>
#include <time.h>

static bool gecerli_ip_mi(const IzlemeYoneticisi *izleme, int ip_indeks) {
    return izleme != NULL &&
           izleme->kilit_hazir &&
           ip_indeks >= 0 &&
           (size_t)ip_indeks < izleme->kayit_sayisi;
}

static bool gecerli_kaynak_mi(int kaynak_indeks) {
    return kaynak_indeks >= 0 && kaynak_indeks < MAKS_TAMPON;
}

/* Bir sonraki mutlak zamanı (CLOCK_REALTIME + ms) hesaplar */
static void zaman_ekle_ms(struct timespec *ts, int ms) {
    clock_gettime(CLOCK_REALTIME, ts);
    ts->tv_sec += ms / 1000;
    ts->tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L) {
        ts->tv_sec += 1;
        ts->tv_nsec -= 1000000000L;
    }
}

/* İş parçacığında bekleyen kurban işaretini okur ve sıfırlar */
static bool kurban_bayragini_tuket(IzlemeYoneticisi *izleme, int ip_indeks) {
    if (!gecerli_ip_mi(izleme, ip_indeks)) {
        return false;
    }

    pthread_mutex_lock(&izleme->kilit);
    bool kurban = izleme->kayitlar[ip_indeks].kurban_istendi;
    if (kurban) {
        izleme->kayitlar[ip_indeks].kurban_istendi = false;
    }
    pthread_mutex_unlock(&izleme->kilit);
    return kurban;
}

bool izleme_baslat(IzlemeYoneticisi *izleme,
                   const Yapilandirma *yap,
                   Logger *logger) {
    if (izleme == NULL || yap == NULL) {
        return false;
    }

    memset(izleme, 0, sizeof(*izleme));
    izleme->logger = logger;

    if (pthread_mutex_init(&izleme->kilit, NULL) != 0) {
        return false;
    }
    izleme->kilit_hazir = true;

    long simdi = monotonik_simdi_ms();
    uint64_t simdi_ns = monotonik_simdi_ns();

    /* Tampon adlarını kaynak tablosuna kopyala */
    izleme->kaynak_sayisi = yap->tampon_sayisi;
    for (size_t i = 0; i < yap->tampon_sayisi; i++) {
        metin_kopyala(izleme->kaynak_adlari[i],
                      sizeof(izleme->kaynak_adlari[i]),
                      yap->tamponlar[i].ad);
    }

    /* İş parçacığı izleme kayıtlarını başlat */
    izleme->kayit_sayisi = yap->is_parcacigi_sayisi;
    for (size_t i = 0; i < yap->is_parcacigi_sayisi; i++) {
        IsParcacigiIzleme *kayit = &izleme->kayitlar[i];
        metin_kopyala(kayit->id, sizeof(kayit->id), yap->is_parcaciklari[i].id);
        kayit->durum = DURUM_BASLAMADI;
        kayit->bekleme_turu = BEKLEME_YOK;
        kayit->beklenen_kaynak_indeks = -1;
        kayit->durum_baslangic_ms = simdi;
        kayit->durum_baslangic_ns = simdi_ns;
        kayit->durum_nesil = 1;
    }

    return true;
}

void izleme_kapat(IzlemeYoneticisi *izleme) {
    if (izleme == NULL) {
        return;
    }

    if (izleme->kilit_hazir) {
        pthread_mutex_destroy(&izleme->kilit);
        izleme->kilit_hazir = false;
    }
}

bool kaynak_kilidi_baslat(KaynakKilidi *rk, int indeks, const char *ad) {
    if (rk == NULL || ad == NULL) {
        return false;
    }

    memset(rk, 0, sizeof(*rk));
    rk->indeks = indeks;
    rk->sahip_ip_indeks = -1;

    if (!metin_kopyala(rk->ad, sizeof(rk->ad), ad)) {
        return false;
    }

    if (pthread_mutex_init(&rk->ic_kilit, NULL) != 0) {
        return false;
    }

    if (pthread_cond_init(&rk->musait, NULL) != 0) {
        pthread_mutex_destroy(&rk->ic_kilit);
        return false;
    }

    rk->hazir = true;
    return true;
}

void kaynak_kilidi_yok_et(KaynakKilidi *rk) {
    if (rk == NULL || !rk->hazir) {
        return;
    }

    pthread_cond_destroy(&rk->musait);
    pthread_mutex_destroy(&rk->ic_kilit);
    rk->hazir = false;
}

void sync_durum_guncelle(IzlemeYoneticisi *izleme,
                         int ip_indeks,
                         IsParcacigiDurumu yeni_durum) {
    if (!gecerli_ip_mi(izleme, ip_indeks)) {
        return;
    }

    long simdi = monotonik_simdi_ms();
    uint64_t simdi_ns = monotonik_simdi_ns();

    pthread_mutex_lock(&izleme->kilit);
    IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
    kayit->durum = yeni_durum;
    kayit->bekleme_turu = BEKLEME_YOK;
    kayit->beklenen_kaynak[0] = '\0';
    kayit->beklenen_kaynak_indeks = -1;
    kayit->durum_baslangic_ms = simdi;
    kayit->durum_baslangic_ns = simdi_ns;
    kayit->durum_nesil++;
    pthread_mutex_unlock(&izleme->kilit);
}

/* Kilit beklemesinden çıkarken geçen süreyi (kapanış ve kurban dahil) kaydeder */
static void kilit_bekleme_cikis_kaydet(IzlemeYoneticisi *izleme,
                                       int ip_indeks,
                                       uint64_t baslangic_ns) {
    if (!gecerli_ip_mi(izleme, ip_indeks)) {
        return;
    }

    long simdi = monotonik_simdi_ms();
    uint64_t simdi_ns = monotonik_simdi_ns();
    uint64_t gecen_ns = (simdi_ns >= baslangic_ns) ? (simdi_ns - baslangic_ns) : 0;

    pthread_mutex_lock(&izleme->kilit);
    IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
    kayit->kilit_bloke_ns += gecen_ns;
    kayit->toplam_bloke_ms += (long)(gecen_ns / 1000000ULL);
    kayit->durum = DURUM_CALISIYOR;
    kayit->bekleme_turu = BEKLEME_YOK;
    kayit->beklenen_kaynak[0] = '\0';
    kayit->beklenen_kaynak_indeks = -1;
    kayit->durum_baslangic_ms = simdi;
    kayit->durum_baslangic_ns = simdi_ns;
    kayit->durum_nesil++;
    pthread_mutex_unlock(&izleme->kilit);
}

void sync_kilit_al(IzlemeYoneticisi *izleme,
                   int ip_indeks,
                   pthread_mutex_t *kilit,
                   int kaynak_indeks,
                   const char *kaynak_adi) {
    const char *gorunen_kaynak = (kaynak_adi != NULL) ? kaynak_adi : "?";
    char ip_id[MAKS_ISIM_UZUNLUGU] = "SISTEM";
    long bekleme_baslangic = monotonik_simdi_ms();
    uint64_t bekleme_baslangic_ns = monotonik_simdi_ns();

    /* İzleme tablosunda bekleme durumunu işaretle (yaprak kilit) */
    if (gecerli_ip_mi(izleme, ip_indeks)) {
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        metin_kopyala(ip_id, sizeof(ip_id), kayit->id);
        kayit->durum = DURUM_KILIT_BEKLIYOR;
        kayit->bekleme_turu = BEKLEME_KILIT;
        metin_kopyala(kayit->beklenen_kaynak,
                      sizeof(kayit->beklenen_kaynak),
                      gorunen_kaynak);
        kayit->beklenen_kaynak_indeks = kaynak_indeks;
        kayit->durum_baslangic_ms = bekleme_baslangic;
        kayit->durum_baslangic_ns = bekleme_baslangic_ns;
        kayit->durum_nesil++;
        kayit->kilit_bekleme_sayisi++;
        pthread_mutex_unlock(&izleme->kilit);
    }

    /* Gerçek kilitleme çağrısı */
    pthread_mutex_lock(kilit);

    long alindi_zamani = monotonik_simdi_ms();
    uint64_t alindi_ns = monotonik_simdi_ns();
    uint64_t gecen_ns = (alindi_ns >= bekleme_baslangic_ns)
                            ? (alindi_ns - bekleme_baslangic_ns)
                            : 0;
    long gecen_ms = (long)(gecen_ns / 1000000ULL);

    /* Sahiplik bilgisini güncelle ve bekleme bilgisini temizle */
    if (gecerli_ip_mi(izleme, ip_indeks)) {
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        if (gecerli_kaynak_mi(kaynak_indeks)) {
            kayit->tutulan_kaynaklar[kaynak_indeks] = true;
        }
        kayit->durum = DURUM_CALISIYOR;
        kayit->bekleme_turu = BEKLEME_YOK;
        kayit->beklenen_kaynak[0] = '\0';
        kayit->beklenen_kaynak_indeks = -1;
        kayit->durum_baslangic_ms = alindi_zamani;
        kayit->durum_baslangic_ns = alindi_ns;
        kayit->durum_nesil++;
        kayit->kilit_bloke_ns += gecen_ns;
        kayit->toplam_bloke_ms += gecen_ms;
        pthread_mutex_unlock(&izleme->kilit);

        logger_yaz(izleme->logger, LOG_TUR_KILIT, ip_id,
                   "İş parçacığı %s, %s kilidini aldı (bekleme: %ld ms).",
                   ip_id, gorunen_kaynak, gecen_ms);
    }
}

void sync_kilit_birak(IzlemeYoneticisi *izleme,
                      int ip_indeks,
                      pthread_mutex_t *kilit,
                      int kaynak_indeks,
                      const char *kaynak_adi) {
    const char *gorunen_kaynak = (kaynak_adi != NULL) ? kaynak_adi : "?";
    char ip_id[MAKS_ISIM_UZUNLUGU] = "SISTEM";

    /*
     * Sahiplik bayrağını kilidi bırakmadan hemen önce temizle ki
     * kilidi devralan başka bir iş parçacığı ile çakışan anlık görüntü oluşmasın.
     */
    if (gecerli_ip_mi(izleme, ip_indeks)) {
        long simdi = monotonik_simdi_ms();
        uint64_t simdi_ns = monotonik_simdi_ns();
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        metin_kopyala(ip_id, sizeof(ip_id), kayit->id);
        if (gecerli_kaynak_mi(kaynak_indeks)) {
            kayit->tutulan_kaynaklar[kaynak_indeks] = false;
        }
        kayit->durum_baslangic_ms = simdi;
        kayit->durum_baslangic_ns = simdi_ns;
        kayit->durum_nesil++;
        pthread_mutex_unlock(&izleme->kilit);
    }

    /* Gerçek kilit bırakma çağrısı */
    pthread_mutex_unlock(kilit);

    /* Loglamayı kilit dışında yap */
    if (gecerli_ip_mi(izleme, ip_indeks)) {
        logger_yaz(izleme->logger, LOG_TUR_KILIT, ip_id,
                   "İş parçacığı %s, %s kilidini bıraktı.",
                   ip_id, gorunen_kaynak);
    }
}

KilitSonuc sync_kaynak_kilit_al(IzlemeYoneticisi *izleme,
                                int ip_indeks,
                                KaynakKilidi *rk,
                                atomic_bool *kapanis_istendi) {
    if (rk == NULL || !rk->hazir) {
        return KILIT_KAPANIS;
    }

    char ip_id[MAKS_ISIM_UZUNLUGU] = "SISTEM";
    long bekleme_baslangic = monotonik_simdi_ms();
    uint64_t bekleme_baslangic_ns = monotonik_simdi_ns();

    if (gecerli_ip_mi(izleme, ip_indeks)) {
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        metin_kopyala(ip_id, sizeof(ip_id), kayit->id);
        kayit->durum = DURUM_KILIT_BEKLIYOR;
        kayit->bekleme_turu = BEKLEME_KILIT;
        metin_kopyala(kayit->beklenen_kaynak,
                      sizeof(kayit->beklenen_kaynak),
                      rk->ad);
        kayit->beklenen_kaynak_indeks = rk->indeks;
        kayit->durum_baslangic_ms = bekleme_baslangic;
        kayit->durum_baslangic_ns = bekleme_baslangic_ns;
        kayit->durum_nesil++;
        kayit->kilit_bekleme_sayisi++;
        pthread_mutex_unlock(&izleme->kilit);
    }

    pthread_mutex_lock(&rk->ic_kilit);

    while (rk->kilitli) {
        if (rk->kapaniyor || (kapanis_istendi != NULL && atomic_load(kapanis_istendi))) {
            pthread_mutex_unlock(&rk->ic_kilit);
            kilit_bekleme_cikis_kaydet(izleme, ip_indeks, bekleme_baslangic_ns);
            return KILIT_KAPANIS;
        }

        if (kurban_bayragini_tuket(izleme, ip_indeks)) {
            pthread_mutex_unlock(&rk->ic_kilit);
            kilit_bekleme_cikis_kaydet(izleme, ip_indeks, bekleme_baslangic_ns);
            return KILIT_KURBAN;
        }

        /* Kısa zaman aşımı: sinyal yarışı durumunda bile kapanış/kurban yakalanır */
        struct timespec son_zaman;
        zaman_ekle_ms(&son_zaman, 25);
        int sonuc = pthread_cond_timedwait(&rk->musait, &rk->ic_kilit, &son_zaman);
        (void)sonuc;
    }

    /* Kapanış bekleme sırasında geldiyse kilidi almadan çık */
    if (rk->kapaniyor || (kapanis_istendi != NULL && atomic_load(kapanis_istendi))) {
        pthread_mutex_unlock(&rk->ic_kilit);
        kilit_bekleme_cikis_kaydet(izleme, ip_indeks, bekleme_baslangic_ns);
        return KILIT_KAPANIS;
    }

    rk->kilitli = true;
    rk->sahip_ip_indeks = ip_indeks;

    long alindi_zamani = monotonik_simdi_ms();
    uint64_t alindi_ns = monotonik_simdi_ns();
    uint64_t gecen_ns = (alindi_ns >= bekleme_baslangic_ns)
                            ? (alindi_ns - bekleme_baslangic_ns)
                            : 0;
    long gecen_ms = (long)(gecen_ns / 1000000ULL);

    if (gecerli_ip_mi(izleme, ip_indeks)) {
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        if (gecerli_kaynak_mi(rk->indeks)) {
            kayit->tutulan_kaynaklar[rk->indeks] = true;
        }
        kayit->durum = DURUM_CALISIYOR;
        kayit->bekleme_turu = BEKLEME_YOK;
        kayit->beklenen_kaynak[0] = '\0';
        kayit->beklenen_kaynak_indeks = -1;
        kayit->durum_baslangic_ms = alindi_zamani;
        kayit->durum_baslangic_ns = alindi_ns;
        kayit->durum_nesil++;
        kayit->kilit_bloke_ns += gecen_ns;
        kayit->toplam_bloke_ms += gecen_ms;
        kayit->kurban_istendi = false;
        pthread_mutex_unlock(&izleme->kilit);
    }

    pthread_mutex_unlock(&rk->ic_kilit);

    if (gecerli_ip_mi(izleme, ip_indeks)) {
        logger_yaz(izleme->logger, LOG_TUR_KILIT, ip_id,
                   "İş parçacığı %s, %s kilidini aldı (bekleme: %ld ms).",
                   ip_id, rk->ad, gecen_ms);
    }

    return KILIT_ALINDI;
}

void sync_kaynak_kilit_birak(IzlemeYoneticisi *izleme,
                             int ip_indeks,
                             KaynakKilidi *rk) {
    if (rk == NULL || !rk->hazir) {
        return;
    }

    char ip_id[MAKS_ISIM_UZUNLUGU] = "SISTEM";

    pthread_mutex_lock(&rk->ic_kilit);

    if (gecerli_ip_mi(izleme, ip_indeks)) {
        long simdi = monotonik_simdi_ms();
        uint64_t simdi_ns = monotonik_simdi_ns();
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        metin_kopyala(ip_id, sizeof(ip_id), kayit->id);
        if (gecerli_kaynak_mi(rk->indeks)) {
            kayit->tutulan_kaynaklar[rk->indeks] = false;
        }
        kayit->durum_baslangic_ms = simdi;
        kayit->durum_baslangic_ns = simdi_ns;
        kayit->durum_nesil++;
        pthread_mutex_unlock(&izleme->kilit);
    }

    rk->kilitli = false;
    rk->sahip_ip_indeks = -1;
    pthread_cond_broadcast(&rk->musait);

    pthread_mutex_unlock(&rk->ic_kilit);

    if (gecerli_ip_mi(izleme, ip_indeks)) {
        logger_yaz(izleme->logger, LOG_TUR_KILIT, ip_id,
                   "İş parçacığı %s, %s kilidini bıraktı.",
                   ip_id, rk->ad);
    }
}

void sync_kurban_isaretle(IzlemeYoneticisi *izleme, int ip_indeks) {
    if (!gecerli_ip_mi(izleme, ip_indeks)) {
        return;
    }

    pthread_mutex_lock(&izleme->kilit);
    izleme->kayitlar[ip_indeks].kurban_istendi = true;
    izleme->kayitlar[ip_indeks].kurban_sayisi++;
    pthread_mutex_unlock(&izleme->kilit);
}

void sync_kaynak_kilit_uyandir(KaynakKilidi *rk) {
    if (rk == NULL || !rk->hazir) {
        return;
    }

    pthread_mutex_lock(&rk->ic_kilit);
    pthread_cond_broadcast(&rk->musait);
    pthread_mutex_unlock(&rk->ic_kilit);
}

void sync_kaynak_kilit_kapatma_uyandir(KaynakKilidi *rk) {
    if (rk == NULL || !rk->hazir) {
        return;
    }

    pthread_mutex_lock(&rk->ic_kilit);
    rk->kapaniyor = true;
    pthread_cond_broadcast(&rk->musait);
    pthread_mutex_unlock(&rk->ic_kilit);
}

void sync_kosul_bekle(IzlemeYoneticisi *izleme,
                      int ip_indeks,
                      pthread_cond_t *kosul,
                      pthread_mutex_t *kilit,
                      int kaynak_indeks,
                      const char *kaynak_adi,
                      BeklemeTuru bekleme_turu,
                      unsigned long bekleme_buffer_nesli) {
    const char *gorunen_kaynak = (kaynak_adi != NULL) ? kaynak_adi : "?";
    char ip_id[MAKS_ISIM_UZUNLUGU] = "SISTEM";
    long bekleme_baslangic = monotonik_simdi_ms();
    uint64_t bekleme_baslangic_ns = monotonik_simdi_ns();

    IsParcacigiDurumu yeni_durum = (bekleme_turu == BEKLEME_DOLU_TAMPON)
                                       ? DURUM_TAMPON_DOLU_BEKLIYOR
                                       : DURUM_TAMPON_BOS_BEKLIYOR;

    /* pthread_cond_wait kilidi atomik olarak bıraktığı için sahipliği kaldır */
    if (gecerli_ip_mi(izleme, ip_indeks)) {
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        metin_kopyala(ip_id, sizeof(ip_id), kayit->id);
        if (gecerli_kaynak_mi(kaynak_indeks)) {
            kayit->tutulan_kaynaklar[kaynak_indeks] = false;
        }
        kayit->durum = yeni_durum;
        kayit->bekleme_turu = bekleme_turu;
        metin_kopyala(kayit->beklenen_kaynak,
                      sizeof(kayit->beklenen_kaynak),
                      gorunen_kaynak);
        kayit->beklenen_kaynak_indeks = kaynak_indeks;
        kayit->bekleme_buffer_nesli = bekleme_buffer_nesli;
        kayit->durum_baslangic_ms = bekleme_baslangic;
        kayit->durum_baslangic_ns = bekleme_baslangic_ns;
        kayit->durum_nesil++;
        if (bekleme_turu == BEKLEME_DOLU_TAMPON) {
            kayit->dolu_bekleme_sayisi++;
        } else if (bekleme_turu == BEKLEME_BOS_TAMPON) {
            kayit->bos_bekleme_sayisi++;
        }
        pthread_mutex_unlock(&izleme->kilit);
    }

    /* Gerçek koşul değişkeni beklemesi */
    pthread_cond_wait(kosul, kilit);

    long uyandi_zamani = monotonik_simdi_ms();
    uint64_t uyandi_ns = monotonik_simdi_ns();
    uint64_t gecen_ns = (uyandi_ns >= bekleme_baslangic_ns)
                            ? (uyandi_ns - bekleme_baslangic_ns)
                            : 0;
    long gecen_ms = (long)(gecen_ns / 1000000ULL);

    /* Uyandığında kilit atomik olarak yeniden alınmış olur */
    if (gecerli_ip_mi(izleme, ip_indeks)) {
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        if (gecerli_kaynak_mi(kaynak_indeks)) {
            kayit->tutulan_kaynaklar[kaynak_indeks] = true;
        }
        kayit->durum = DURUM_CALISIYOR;
        kayit->bekleme_turu = BEKLEME_YOK;
        kayit->beklenen_kaynak[0] = '\0';
        kayit->beklenen_kaynak_indeks = -1;
        kayit->durum_baslangic_ms = uyandi_zamani;
        kayit->durum_baslangic_ns = uyandi_ns;
        kayit->durum_nesil++;
        if (bekleme_turu == BEKLEME_DOLU_TAMPON) {
            kayit->dolu_bloke_ns += gecen_ns;
        } else if (bekleme_turu == BEKLEME_BOS_TAMPON) {
            kayit->bos_bloke_ns += gecen_ns;
        }
        kayit->toplam_bloke_ms += gecen_ms;
        pthread_mutex_unlock(&izleme->kilit);

        logger_yaz(izleme->logger, LOG_TUR_KILIT, ip_id,
                   "İş parçacığı %s, %s koşul beklemesinden uyandı (%ld ms).",
                   ip_id, gorunen_kaynak, gecen_ms);
    }
}

void sync_sinyal_gonder(pthread_cond_t *kosul) {
    if (kosul != NULL) {
        pthread_cond_signal(kosul);
    }
}

void sync_yayin_gonder(pthread_cond_t *kosul) {
    if (kosul != NULL) {
        pthread_cond_broadcast(kosul);
    }
}

bool izleme_kaydi_al(IzlemeYoneticisi *izleme,
                     int ip_indeks,
                     IsParcacigiIzleme *kopya) {
    if (!gecerli_ip_mi(izleme, ip_indeks) || kopya == NULL) {
        return false;
    }

    pthread_mutex_lock(&izleme->kilit);
    *kopya = izleme->kayitlar[ip_indeks];
    pthread_mutex_unlock(&izleme->kilit);
    return true;
}

bool izleme_tum_kayitlari_al(IzlemeYoneticisi *izleme,
                             IsParcacigiIzleme *hedef_kayitlar,
                             size_t *kayit_sayisi,
                             char kaynak_adlari[MAKS_TAMPON][MAKS_ISIM_UZUNLUGU],
                             size_t *kaynak_sayisi) {
    if (izleme == NULL || !izleme->kilit_hazir ||
        hedef_kayitlar == NULL || kayit_sayisi == NULL) {
        return false;
    }

    pthread_mutex_lock(&izleme->kilit);
    *kayit_sayisi = izleme->kayit_sayisi;
    memcpy(hedef_kayitlar,
           izleme->kayitlar,
           izleme->kayit_sayisi * sizeof(IsParcacigiIzleme));

    if (kaynak_adlari != NULL && kaynak_sayisi != NULL) {
        *kaynak_sayisi = izleme->kaynak_sayisi;
        memcpy(kaynak_adlari,
               izleme->kaynak_adlari,
               izleme->kaynak_sayisi * sizeof(kaynak_adlari[0]));
    }
    pthread_mutex_unlock(&izleme->kilit);
    return true;
}

const char *durum_metni(IsParcacigiDurumu durum) {
    switch (durum) {
        case DURUM_BASLAMADI:            return "Başlamadı";
        case DURUM_CALISIYOR:            return "Çalışıyor";
        case DURUM_UYUYOR:               return "Uyuyor";
        case DURUM_KILIT_BEKLIYOR:       return "Kilit Bekliyor";
        case DURUM_TAMPON_DOLU_BEKLIYOR: return "Dolu Tampon Bekliyor";
        case DURUM_TAMPON_BOS_BEKLIYOR:  return "Boş Tampon Bekliyor";
        case DURUM_BITTI:                return "Bitti";
        default:                         return "Bilinmeyen";
    }
}
