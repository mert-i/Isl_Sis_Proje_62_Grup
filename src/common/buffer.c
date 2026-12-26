#include "common/buffer.h"
#include "common/utils.h"

#include <stdlib.h>
#include <string.h>

/* Kilit halihazırda tutuluyorken dolu kontrolü */
static bool tampon_dolu_ic(const SinirliTampon *tampon) {
    return tampon->eleman_sayisi >= tampon->kapasite;
}

/* Kilit halihazırda tutuluyorken boş kontrolü */
static bool tampon_bos_ic(const SinirliTampon *tampon) {
    return tampon->eleman_sayisi == 0;
}

bool tampon_baslat(SinirliTampon *tampon,
                   int indeks,
                   const char *ad,
                   int kapasite) {
    if (tampon == NULL || ad == NULL || kapasite <= 0) {
        return false;
    }

    memset(tampon, 0, sizeof(*tampon));
    tampon->indeks = indeks;
    tampon->kapasite = kapasite;

    if (!metin_kopyala(tampon->ad, sizeof(tampon->ad), ad)) {
        return false;
    }

    tampon->veriler = (int *)calloc((size_t)kapasite, sizeof(int));
    if (tampon->veriler == NULL) {
        return false;
    }

    tampon->ekleme_zamanlari_ns = (uint64_t *)calloc((size_t)kapasite, sizeof(uint64_t));
    if (tampon->ekleme_zamanlari_ns == NULL) {
        free(tampon->veriler);
        tampon->veriler = NULL;
        return false;
    }

    if (pthread_mutex_init(&tampon->kilit, NULL) != 0) {
        free(tampon->ekleme_zamanlari_ns);
        tampon->ekleme_zamanlari_ns = NULL;
        free(tampon->veriler);
        tampon->veriler = NULL;
        return false;
    }

    if (pthread_cond_init(&tampon->dolu_degil, NULL) != 0) {
        pthread_mutex_destroy(&tampon->kilit);
        free(tampon->ekleme_zamanlari_ns);
        tampon->ekleme_zamanlari_ns = NULL;
        free(tampon->veriler);
        tampon->veriler = NULL;
        return false;
    }

    if (pthread_cond_init(&tampon->bos_degil, NULL) != 0) {
        pthread_cond_destroy(&tampon->dolu_degil);
        pthread_mutex_destroy(&tampon->kilit);
        free(tampon->ekleme_zamanlari_ns);
        tampon->ekleme_zamanlari_ns = NULL;
        free(tampon->veriler);
        tampon->veriler = NULL;
        return false;
    }

    tampon->hazir = true;
    return true;
}

void tampon_yok_et(SinirliTampon *tampon) {
    if (tampon == NULL || !tampon->hazir) {
        return;
    }

    pthread_cond_destroy(&tampon->bos_degil);
    pthread_cond_destroy(&tampon->dolu_degil);
    pthread_mutex_destroy(&tampon->kilit);

    free(tampon->ekleme_zamanlari_ns);
    tampon->ekleme_zamanlari_ns = NULL;
    free(tampon->veriler);
    tampon->veriler = NULL;
    tampon->hazir = false;
}

bool tampon_dolu_mu(SinirliTampon *tampon) {
    if (tampon == NULL || !tampon->hazir) {
        return false;
    }

    sync_kilit_al(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    bool dolu = tampon_dolu_ic(tampon);
    sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    return dolu;
}

bool tampon_bos_mu(SinirliTampon *tampon) {
    if (tampon == NULL || !tampon->hazir) {
        return true;
    }

    sync_kilit_al(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    bool bos = tampon_bos_ic(tampon);
    sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    return bos;
}

int tampon_mevcut_sayi(SinirliTampon *tampon) {
    if (tampon == NULL || !tampon->hazir) {
        return 0;
    }

    sync_kilit_al(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    int sayi = tampon->eleman_sayisi;
    sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    return sayi;
}

bool tampon_goruntusu_al(SinirliTampon *tampon, TamponGoruntusu *goruntu) {
    if (tampon == NULL || !tampon->hazir || goruntu == NULL) {
        return false;
    }

    sync_kilit_al(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    goruntu->eleman_sayisi = tampon->eleman_sayisi;
    goruntu->kapasite = tampon->kapasite;
    goruntu->toplam_eklenen = tampon->toplam_eklenen;
    goruntu->toplam_cikarilan = tampon->toplam_cikarilan;
    goruntu->kapaniyor = tampon->kapaniyor;
    sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    return true;
}

bool tampon_ekle(SinirliTampon *tampon,
                 IzlemeYoneticisi *izleme,
                 int ip_indeks,
                 const char *ip_id,
                 Logger *logger,
                 int veri) {
    if (tampon == NULL || !tampon->hazir) {
        return false;
    }

    sync_kilit_al(izleme, ip_indeks, &tampon->kilit, tampon->indeks, tampon->ad);

    while (tampon_dolu_ic(tampon) && !tampon->kapaniyor) {
        logger_yaz(logger, LOG_TUR_BEKLE, ip_id,
                   "İş parçacığı %s, %s tamponu dolu olduğu için bekliyor (%d/%d).",
                   ip_id, tampon->ad, tampon->eleman_sayisi, tampon->kapasite);
        /*
         * Beklemeye girerken toplam_cikarilan değerini kaydet.
         * İzleyici, bu değer arttıysa sinyalin yolda olduğunu anlar.
         */
        sync_kosul_bekle(izleme, ip_indeks,
                         &tampon->dolu_degil, &tampon->kilit,
                         tampon->indeks, tampon->ad,
                         BEKLEME_DOLU_TAMPON,
                         tampon->toplam_cikarilan);
    }

    if (tampon->kapaniyor) {
        sync_kilit_birak(izleme, ip_indeks, &tampon->kilit, tampon->indeks, tampon->ad);
        return false;
    }

    /* Dairesel FIFO ekleme ve bekleme ölçümü için zaman damgası */
    tampon->veriler[tampon->yazma_indeks] = veri;
    tampon->ekleme_zamanlari_ns[tampon->yazma_indeks] = monotonik_simdi_ns();
    tampon->yazma_indeks = (tampon->yazma_indeks + 1) % tampon->kapasite;
    tampon->eleman_sayisi++;
    tampon->toplam_eklenen++;

    /* Loglama yaprak kilit kullandığı için FIFO sırası logda birebir korunur */
    logger_yaz(logger, LOG_TUR_URET, ip_id,
               "Öğe üretildi: %d -> %s (doluluk: %d/%d).",
               veri, tampon->ad, tampon->eleman_sayisi, tampon->kapasite);

    sync_sinyal_gonder(&tampon->bos_degil);
    sync_kilit_birak(izleme, ip_indeks, &tampon->kilit, tampon->indeks, tampon->ad);
    return true;
}

bool tampon_ekle_dene(SinirliTampon *tampon,
                      const char *ip_id,
                      Logger *logger,
                      int veri) {
    if (tampon == NULL || !tampon->hazir) {
        return false;
    }

    /* İç tampon kilidi kısa sürelidir; dış KaynakKilidi takibi bozulmaz */
    sync_kilit_al(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);

    if (tampon->kapaniyor || tampon_dolu_ic(tampon)) {
        sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
        return false;
    }

    tampon->veriler[tampon->yazma_indeks] = veri;
    tampon->ekleme_zamanlari_ns[tampon->yazma_indeks] = monotonik_simdi_ns();
    tampon->yazma_indeks = (tampon->yazma_indeks + 1) % tampon->kapasite;
    tampon->eleman_sayisi++;
    tampon->toplam_eklenen++;

    logger_yaz(logger, LOG_TUR_URET, ip_id,
               "Öğe üretildi: %d -> %s (doluluk: %d/%d).",
               veri, tampon->ad, tampon->eleman_sayisi, tampon->kapasite);

    sync_sinyal_gonder(&tampon->bos_degil);
    sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    return true;
}

bool tampon_cikar(SinirliTampon *tampon,
                  IzlemeYoneticisi *izleme,
                  int ip_indeks,
                  const char *ip_id,
                  Logger *logger,
                  int *veri) {
    if (tampon == NULL || !tampon->hazir || veri == NULL) {
        return false;
    }

    sync_kilit_al(izleme, ip_indeks, &tampon->kilit, tampon->indeks, tampon->ad);

    while (tampon_bos_ic(tampon) && !tampon->kapaniyor) {
        logger_yaz(logger, LOG_TUR_BEKLE, ip_id,
                   "İş parçacığı %s, %s tamponu boş olduğu için bekliyor (0/%d).",
                   ip_id, tampon->ad, tampon->kapasite);
        /*
         * Beklemeye girerken toplam_eklenen değerini kaydet.
         * İzleyici, bu değer arttıysa sinyalin yolda olduğunu anlar.
         */
        sync_kosul_bekle(izleme, ip_indeks,
                         &tampon->bos_degil, &tampon->kilit,
                         tampon->indeks, tampon->ad,
                         BEKLEME_BOS_TAMPON,
                         tampon->toplam_eklenen);
    }

    if (tampon->kapaniyor) {
        sync_kilit_birak(izleme, ip_indeks, &tampon->kilit, tampon->indeks, tampon->ad);
        return false;
    }

    /* Dairesel FIFO çıkarma ve öğenin tamponda kaldığı süreyi ölç */
    uint64_t simdi_ns = monotonik_simdi_ns();
    uint64_t eklenme_ns = tampon->ekleme_zamanlari_ns[tampon->okuma_indeks];
    if (eklenme_ns > 0 && simdi_ns >= eklenme_ns) {
        tampon->toplam_oge_bekleme_ns += (simdi_ns - eklenme_ns);
        tampon->oge_bekleme_sayisi++;
    }
    *veri = tampon->veriler[tampon->okuma_indeks];
    tampon->okuma_indeks = (tampon->okuma_indeks + 1) % tampon->kapasite;
    tampon->eleman_sayisi--;
    tampon->toplam_cikarilan++;

    logger_yaz(logger, LOG_TUR_TUKET, ip_id,
               "Öğe tüketildi: %d <- %s (doluluk: %d/%d).",
               *veri, tampon->ad, tampon->eleman_sayisi, tampon->kapasite);

    sync_sinyal_gonder(&tampon->dolu_degil);
    sync_kilit_birak(izleme, ip_indeks, &tampon->kilit, tampon->indeks, tampon->ad);
    return true;
}

bool tampon_cikar_dene(SinirliTampon *tampon,
                       const char *ip_id,
                       Logger *logger,
                       int *veri) {
    if (tampon == NULL || !tampon->hazir || veri == NULL) {
        return false;
    }

    sync_kilit_al(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);

    if (tampon->kapaniyor || tampon_bos_ic(tampon)) {
        sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
        return false;
    }

    uint64_t simdi_ns = monotonik_simdi_ns();
    uint64_t eklenme_ns = tampon->ekleme_zamanlari_ns[tampon->okuma_indeks];
    if (eklenme_ns > 0 && simdi_ns >= eklenme_ns) {
        tampon->toplam_oge_bekleme_ns += (simdi_ns - eklenme_ns);
        tampon->oge_bekleme_sayisi++;
    }
    *veri = tampon->veriler[tampon->okuma_indeks];
    tampon->okuma_indeks = (tampon->okuma_indeks + 1) % tampon->kapasite;
    tampon->eleman_sayisi--;
    tampon->toplam_cikarilan++;

    logger_yaz(logger, LOG_TUR_TUKET, ip_id,
               "Öğe tüketildi: %d <- %s (doluluk: %d/%d).",
               *veri, tampon->ad, tampon->eleman_sayisi, tampon->kapasite);

    sync_sinyal_gonder(&tampon->dolu_degil);
    sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    return true;
}

void tampon_kapatma_uyandir(SinirliTampon *tampon) {
    if (tampon == NULL || !tampon->hazir) {
        return;
    }

    sync_kilit_al(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
    tampon->kapaniyor = true;
    sync_yayin_gonder(&tampon->dolu_degil);
    sync_yayin_gonder(&tampon->bos_degil);
    sync_kilit_birak(NULL, -1, &tampon->kilit, tampon->indeks, tampon->ad);
}
