#include "producer.h"
#include "common/task.h"
#include "common/utils.h"

void *uretici_calistir(void *arg) {
    IsParcacigiGorevi *gorev = (IsParcacigiGorevi *)arg;

    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Üretici başlatıldı (-> %s, aralık: %d ms).",
               gorev->cikti->ad, gorev->bilgi->aralik_ms);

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

    sync_durum_guncelle(gorev->izleme, gorev->ip_indeks, DURUM_BITTI);
    logger_yaz(gorev->logger, LOG_TUR_BILGI, gorev->bilgi->id,
               "Üretici sonlandı (üretilen: %lu).",
               gorev->uretilen);
    return NULL;
}
