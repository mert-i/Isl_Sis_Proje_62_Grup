#include "consumer.h"
#include "common/task.h"
#include "common/utils.h"

void *tuketici_calistir(void *arg) {
    IsParcacigiGorevi *gorev = (IsParcacigiGorevi *)arg;

    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Tüketici başlatıldı (%s ->, işlem süresi: %d ms).",
               gorev->girdi->ad, gorev->bilgi->aralik_ms);

    while (!atomic_load(gorev->kapanis_istendi)) {
        int veri = 0;

        sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_CALISIYOR);

        if (!tampon_cikar(gorev->girdi,
                          gorev->izleme,
                          gorev->ip_indeks,
                          gorev->bilgi->id,
                          gorev->logger,
                          &veri)) {
            break;
        }

        gorev->tuketilen++;

        /* Hesaplama süresini hiçbir kilit tutmadan simüle et */
        sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
        uyku_bekle_kontrol(gorev->bilgi->aralik_ms, gorev->kapanis_istendi);
    }

    sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_BITTI);
    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Tüketici sonlandı (tüketilen: %lu).",
               gorev->tuketilen);
    return NULL;
}

void *tuketici_uretici_calistir(void *arg) {
    IsParcacigiGorevi *gorev = (IsParcacigiGorevi *)arg;

    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Tüketici-Üretici başlatıldı (%s -> %s, süre: %d ms).",
               gorev->girdi->ad, gorev->cikti->ad, gorev->bilgi->aralik_ms);

    while (!atomic_load(gorev->kapanis_istendi)) {
        int veri = 0;

        sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_CALISIYOR);

        if (!tampon_cikar(gorev->girdi,
                          gorev->izleme,
                          gorev->ip_indeks,
                          gorev->bilgi->id,
                          gorev->logger,
                          &veri)) {
            break;
        }

        /* Öğe tampondan alındı ve artık bu iş parçacığının elinde */
        gorev->tuketilen++;
        gorev->elinde_oge = 1;

        /* İşleme süresini hiçbir kilit tutmadan simüle et */
        sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
        uyku_bekle_kontrol(gorev->bilgi->aralik_ms, gorev->kapanis_istendi);

        if (atomic_load(gorev->kapanis_istendi)) {
            /* Kapanış uyku sırasında geldi; öğe elde kalmış sayılır */
            break;
        }

        sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_CALISIYOR);

        if (!tampon_ekle(gorev->cikti,
                         gorev->izleme,
                         gorev->ip_indeks,
                         gorev->bilgi->id,
                         gorev->logger,
                         veri)) {
            /* Kapanış bekleme sırasında geldi; öğe çıktıya eklenemedi */
            break;
        }

        gorev->elinde_oge = 0;
        gorev->uretilen++;
    }

    sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_BITTI);
    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Tüketici-Üretici sonlandı (tüketilen: %lu, üretilen: %lu, elde kalan: %lu).",
               gorev->tuketilen, gorev->uretilen, gorev->elinde_oge);
    return NULL;
}
