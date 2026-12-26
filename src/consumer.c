#include "consumer.h"
#include "common/task.h"
#include "common/utils.h"

/*
 * kilit_testi:1 modunda zıt sıralı (A->B / B->A) kesilebilir kaynak kilitleri
 * ile tüketim adımı. Kilit çakışması oluşursa kurtarma kurbanı ilk kilidini
 * bırakıp kilitsiz geri çekilme (backoff) sonrası yeniden dener.
 */
static void tuketici_kilit_testi_dongusu(IsParcacigiGorevi *gorev) {
    uint32_t rng = (uint32_t)(monotonik_simdi_ns() ^ ((uint64_t)(gorev->ip_indeks + 1) * 2654435761ULL));
    int ardisik_kurban = 0;

    while (!atomic_load(gorev->kapanis_istendi)) {
        KilitSonuc s1 = sync_kaynak_kilit_al(gorev->izleme,
                                             gorev->ip_indeks,
                                             gorev->ilk_kilit,
                                             gorev->kapanis_istendi);
        if (s1 == KILIT_KAPANIS) {
            break;
        }
        if (s1 == KILIT_KURBAN) {
            ardisik_kurban++;
            int geri_cekilme_ms = geri_cekilme_hesapla_ms(&rng, ardisik_kurban);
            sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
            uyku_bekle_kontrol(geri_cekilme_ms, gorev->kapanis_istendi);
            continue;
        }

        /* Zıt sıralı kilit alımlarının kesişmesini sağlayan kısa bekleme */
        uyku_bekle_kontrol(2, gorev->kapanis_istendi);

        KilitSonuc s2 = sync_kaynak_kilit_al(gorev->izleme,
                                             gorev->ip_indeks,
                                             gorev->ikinci_kilit,
                                             gorev->kapanis_istendi);
        if (s2 == KILIT_KAPANIS) {
            sync_kaynak_kilit_birak(gorev->izleme, gorev->ip_indeks, gorev->ilk_kilit);
            break;
        }
        if (s2 == KILIT_KURBAN) {
            sync_kaynak_kilit_birak(gorev->izleme, gorev->ip_indeks, gorev->ilk_kilit);
            ardisik_kurban++;
            int geri_cekilme_ms = geri_cekilme_hesapla_ms(&rng, ardisik_kurban);
            sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
            uyku_bekle_kontrol(geri_cekilme_ms, gorev->kapanis_istendi);
            continue;
        }

        /* İki kilit de alındı: ardışık kurban sayacını sıfırla */
        ardisik_kurban = 0;

        int veri = 0;
        if (tampon_cikar_dene(gorev->girdi, gorev->bilgi->id, gorev->logger, &veri)) {
            gorev->tuketilen++;
        }

        sync_kaynak_kilit_birak(gorev->izleme, gorev->ip_indeks, gorev->ikinci_kilit);
        sync_kaynak_kilit_birak(gorev->izleme, gorev->ip_indeks, gorev->ilk_kilit);

        /* Hesaplama süresini hiçbir kilit tutmadan simüle et */
        sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
        uyku_bekle_kontrol(gorev->bilgi->aralik_ms, gorev->kapanis_istendi);
    }
}

void *tuketici_calistir(void *arg) {
    IsParcacigiGorevi *gorev = (IsParcacigiGorevi *)arg;

    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Tüketici başlatıldı (%s ->, işlem süresi: %d ms%s).",
               gorev->girdi->ad, gorev->bilgi->aralik_ms,
               gorev->kilit_testi_etkin ? ", kilit testi etkin" : "");

    if (gorev->kilit_testi_etkin &&
        gorev->ilk_kilit != NULL &&
        gorev->ikinci_kilit != NULL) {
        tuketici_kilit_testi_dongusu(gorev);
    } else {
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
