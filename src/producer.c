#include "producer.h"
#include "common/task.h"
#include "common/utils.h"

/*
 * kilit_testi:1 modunda zıt sıralı (A->B / B->A) kesilebilir kaynak kilitleri
 * ile üretim adımı. Kilit çakışmasını görünür kılmak için ilk kilit alındıktan
 * sonra kısa bir çakışma penceresi bırakılır; kurtarma kurbanı seçildiğinde
 * ilk kilit bırakılır ve kilit tutmadan geri çekilme (backoff) uygulanır.
 */
static void uretici_kilit_testi_dongusu(IsParcacigiGorevi *gorev) {
    uint32_t rng = (uint32_t)(monotonik_simdi_ns() ^ ((uint64_t)(gorev->ip_indeks + 1) * 2654435761ULL));
    int ardisik_kurban = 0;

    while (!atomic_load(gorev->kapanis_istendi)) {
        sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
        uyku_bekle_kontrol(gorev->bilgi->aralik_ms, gorev->kapanis_istendi);
        if (atomic_load(gorev->kapanis_istendi)) {
            break;
        }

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
            /* Kurban seçildi: ilk kilidi bırak, artan+rastgele bekle ve yeniden dene */
            sync_kaynak_kilit_birak(gorev->izleme, gorev->ip_indeks, gorev->ilk_kilit);
            ardisik_kurban++;
            int geri_cekilme_ms = geri_cekilme_hesapla_ms(&rng, ardisik_kurban);
            sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
            uyku_bekle_kontrol(geri_cekilme_ms, gorev->kapanis_istendi);
            continue;
        }

        /* İki kilit de alındı: ardışık kurban sayacını sıfırla */
        ardisik_kurban = 0;

        int veri = atomic_fetch_add(gorev->veri_sayaci, 1) + 1;
        if (tampon_ekle_dene(gorev->cikti, gorev->bilgi->id, gorev->logger, veri)) {
            gorev->uretilen++;
        }

        sync_kaynak_kilit_birak(gorev->izleme, gorev->ip_indeks, gorev->ikinci_kilit);
        sync_kaynak_kilit_birak(gorev->izleme, gorev->ip_indeks, gorev->ilk_kilit);
    }
}

void *uretici_calistir(void *arg) {
    IsParcacigiGorevi *gorev = (IsParcacigiGorevi *)arg;

    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Üretici başlatıldı (-> %s, aralık: %d ms%s).",
               gorev->cikti->ad, gorev->bilgi->aralik_ms,
               gorev->kilit_testi_etkin ? ", kilit testi etkin" : "");

    if (gorev->kilit_testi_etkin &&
        gorev->ilk_kilit != NULL &&
        gorev->ikinci_kilit != NULL) {
        uretici_kilit_testi_dongusu(gorev);
    } else {
        while (!atomic_load(gorev->kapanis_istendi)) {
            /* Üretim aralığı kadar kilitsiz uyu */
            sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_UYUYOR);
            uyku_bekle_kontrol(gorev->bilgi->aralik_ms, gorev->kapanis_istendi);

            if (atomic_load(gorev->kapanis_istendi)) {
                break;
            }

            sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_CALISIYOR);

            int veri = atomic_fetch_add(gorev->veri_sayaci, 1) + 1;

            if (!tampon_ekle(gorev->cikti,
                             gorev->izleme,
                             gorev->ip_indeks,
                             gorev->bilgi->id,
                             gorev->logger,
                             veri)) {
                /* Kapanış nedeniyle tampona eklenmedi; sayaç artırılmaz */
                break;
            }

            gorev->uretilen++;
        }
    }

    sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_BITTI);
    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Üretici sonlandı (üretilen: %lu).",
               gorev->uretilen);
    return NULL;
}
