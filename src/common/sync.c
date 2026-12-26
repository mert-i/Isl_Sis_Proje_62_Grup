#include "common/sync.h"
#include "common/utils.h"

#include <string.h>

static bool gecerli_ip_mi(const IzlemeYoneticisi *izleme, int ip_indeks) {
    return izleme != NULL &&
           izleme->kilit_hazir &&
           ip_indeks >= 0 &&
           (size_t)ip_indeks < izleme->kayit_sayisi;
}

static bool gecerli_kaynak_mi(int kaynak_indeks) {
    return kaynak_indeks >= 0 && kaynak_indeks < MAKS_TAMPON;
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
        kayit->durum_baslangic_ms = simdi;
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

void sync_durum_guncelle(IzlemeYoneticisi *izleme,
                         int ip_indeks,
                         IsParcacigiDurumu yeni_durum) {
    if (!gecerli_ip_mi(izleme, ip_indeks)) {
        return;
    }

    long simdi = monotonik_simdi_ms();

    pthread_mutex_lock(&izleme->kilit);
    IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
    kayit->durum = yeni_durum;
    kayit->bekleme_turu = BEKLEME_YOK;
    kayit->beklenen_kaynak[0] = '\0';
    kayit->durum_baslangic_ms = simdi;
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
        kayit->durum_baslangic_ms = bekleme_baslangic;
        kayit->kilit_bekleme_sayisi++;
        pthread_mutex_unlock(&izleme->kilit);
    }

    /* Gerçek kilitleme çağrısı */
    pthread_mutex_lock(kilit);

    long alindi_zamani = monotonik_simdi_ms();
    long gecen_ms = (alindi_zamani >= bekleme_baslangic)
                        ? (alindi_zamani - bekleme_baslangic)
                        : 0;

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
        kayit->durum_baslangic_ms = alindi_zamani;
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
        pthread_mutex_lock(&izleme->kilit);
        IsParcacigiIzleme *kayit = &izleme->kayitlar[ip_indeks];
        metin_kopyala(ip_id, sizeof(ip_id), kayit->id);
        if (gecerli_kaynak_mi(kaynak_indeks)) {
            kayit->tutulan_kaynaklar[kaynak_indeks] = false;
        }
        kayit->durum_baslangic_ms = simdi;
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

void sync_kosul_bekle(IzlemeYoneticisi *izleme,
                      int ip_indeks,
                      pthread_cond_t *kosul,
                      pthread_mutex_t *kilit,
                      int kaynak_indeks,
                      const char *kaynak_adi,
                      BeklemeTuru bekleme_turu) {
    const char *gorunen_kaynak = (kaynak_adi != NULL) ? kaynak_adi : "?";
    char ip_id[MAKS_ISIM_UZUNLUGU] = "SISTEM";
    long bekleme_baslangic = monotonik_simdi_ms();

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
        kayit->durum_baslangic_ms = bekleme_baslangic;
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
    long gecen_ms = (uyandi_zamani >= bekleme_baslangic)
                        ? (uyandi_zamani - bekleme_baslangic)
                        : 0;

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
        kayit->durum_baslangic_ms = uyandi_zamani;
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
