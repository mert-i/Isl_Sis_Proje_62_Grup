#define _POSIX_C_SOURCE 200809L

#include "common/deadlock.h"
#include "common/utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Tek bir tarama turunda alınan tutarlı anlık görüntü */
typedef struct {
    IsParcacigiIzleme kayitlar[MAKS_IS_PARCACIGI];
    size_t kayit_sayisi;
    char kaynak_adlari[MAKS_TAMPON][MAKS_ISIM_UZUNLUGU];
    size_t kaynak_sayisi;
    TamponGoruntusu tamponlar[MAKS_TAMPON];
    long zaman_ms;
} AnlikGoruntu;

/* İş parçacığının bloke (bekleme) durumunda olup olmadığını döndürür */
static bool bloke_durumda_mi(IsParcacigiDurumu durum) {
    return durum == DURUM_KILIT_BEKLIYOR ||
           durum == DURUM_TAMPON_DOLU_BEKLIYOR ||
           durum == DURUM_TAMPON_BOS_BEKLIYOR;
}

/* Belirtilen kaynak adını kaynak tablosunda arar; yoksa -1 döndürür */
static int kaynak_indeks_bul(const AnlikGoruntu *g, const char *ad) {
    if (ad == NULL || ad[0] == '\0') {
        return -1;
    }
    for (size_t i = 0; i < g->kaynak_sayisi; i++) {
        if (strcmp(g->kaynak_adlari[i], ad) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* Bir iş parçacığının tuttuğu kaynakları okunabilir metne çevirir */
static void tutulan_kaynaklar_metni(const AnlikGoruntu *g,
                                    const IsParcacigiIzleme *ip,
                                    char *cikti,
                                    size_t boyut) {
    size_t konum = 0;
    cikti[0] = '\0';

    for (size_t r = 0; r < g->kaynak_sayisi && r < MAKS_TAMPON; r++) {
        if (ip->tutulan_kaynaklar[r]) {
            int yazilan = snprintf(cikti + konum, boyut - konum,
                                   "%s%s", (konum > 0) ? ", " : "",
                                   g->kaynak_adlari[r]);
            if (yazilan < 0 || (size_t)yazilan >= boyut - konum) {
                break;
            }
            konum += (size_t)yazilan;
        }
    }

    if (konum == 0) {
        metin_kopyala(cikti, boyut, "yok");
    }
}

/* İndeks dizisini artan sırada sıralar (imza oluşturmak için) */
static void indeks_sirala(int *dizi, size_t n) {
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            if (dizi[j] < dizi[i]) {
                int gecici = dizi[i];
                dizi[i] = dizi[j];
                dizi[j] = gecici;
            }
        }
    }
}

/* Kilitlenme kümesi için tekil ve sıradan bağımsız imza üretir */
static void imza_olustur(const AnlikGoruntu *g,
                         const char *onek,
                         const int *katilimcilar,
                         size_t sayi,
                         char *imza,
                         size_t imza_boyut) {
    int sirali[MAKS_IS_PARCACIGI];
    for (size_t i = 0; i < sayi; i++) {
        sirali[i] = katilimcilar[i];
    }
    indeks_sirala(sirali, sayi);

    size_t konum = 0;
    int baslik = snprintf(imza + konum, imza_boyut - konum, "%s:", onek);
    if (baslik > 0 && (size_t)baslik < imza_boyut - konum) {
        konum += (size_t)baslik;
    }

    for (size_t i = 0; i < sayi; i++) {
        int idx = sirali[i];
        const IsParcacigiIzleme *ip = &g->kayitlar[idx];
        int parca = snprintf(imza + konum, imza_boyut - konum,
                             "%s#%d(d=%d,r=%d,n=%lu)",
                             (i > 0) ? "|" : "",
                             idx,
                             (int)ip->durum,
                             ip->beklenen_kaynak_indeks,
                             ip->durum_nesil);
        if (parca < 0 || (size_t)parca >= imza_boyut - konum) {
            break;
        }
        konum += (size_t)parca;
    }
}

/* Bloke olan tüm iş parçacıklarını ve kaynak çekişmesini raporlar */
static void bloke_ve_cekisme_raporla(Logger *logger, const AnlikGoruntu *g) {
    size_t bloke_sayisi = 0;

    for (size_t i = 0; i < g->kayit_sayisi; i++) {
        if (bloke_durumda_mi(g->kayitlar[i].durum)) {
            bloke_sayisi++;
        }
    }

    logger_yaz(logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "Bloke olan iş parçacıkları (%zu/%zu):",
               bloke_sayisi, g->kayit_sayisi);

    for (size_t i = 0; i < g->kayit_sayisi; i++) {
        const IsParcacigiIzleme *ip = &g->kayitlar[i];
        if (!bloke_durumda_mi(ip->durum)) {
            continue;
        }
        char tutulan[128];
        tutulan_kaynaklar_metni(g, ip, tutulan, sizeof(tutulan));
        long bekleme_ms = (g->zaman_ms >= ip->durum_baslangic_ms)
                              ? (g->zaman_ms - ip->durum_baslangic_ms)
                              : 0;
        logger_yaz(logger, LOG_TUR_DEADLOCK, "IZLEYICI",
                   "  - %s | durum: %s | tuttuğu: [%s] | beklediği: %s (%ld ms)",
                   ip->id,
                   durum_metni(ip->durum),
                   tutulan,
                   (ip->beklenen_kaynak[0] != '\0') ? ip->beklenen_kaynak : "-",
                   bekleme_ms);
    }

    /* Kaynak çekişmesi (contention) özeti */
    logger_yaz(logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "Kaynak çekişmesi (contention):");
    for (size_t r = 0; r < g->kaynak_sayisi; r++) {
        char tutanlar[256] = "";
        char bekleyenler[256] = "";
        size_t tutan_konum = 0;
        size_t bekleyen_konum = 0;
        size_t tutan_sayisi = 0;
        size_t bekleyen_sayisi = 0;

        for (size_t i = 0; i < g->kayit_sayisi; i++) {
            const IsParcacigiIzleme *ip = &g->kayitlar[i];
            if (ip->tutulan_kaynaklar[r]) {
                int y = snprintf(tutanlar + tutan_konum,
                                 sizeof(tutanlar) - tutan_konum,
                                 "%s%s", (tutan_konum > 0) ? ", " : "", ip->id);
                if (y > 0 && (size_t)y < sizeof(tutanlar) - tutan_konum) {
                    tutan_konum += (size_t)y;
                }
                tutan_sayisi++;
            }
            if (bloke_durumda_mi(ip->durum) &&
                ip->beklenen_kaynak_indeks == (int)r) {
                int y = snprintf(bekleyenler + bekleyen_konum,
                                 sizeof(bekleyenler) - bekleyen_konum,
                                 "%s%s", (bekleyen_konum > 0) ? ", " : "", ip->id);
                if (y > 0 && (size_t)y < sizeof(bekleyenler) - bekleyen_konum) {
                    bekleyen_konum += (size_t)y;
                }
                bekleyen_sayisi++;
            }
        }

        logger_yaz(logger, LOG_TUR_DEADLOCK, "IZLEYICI",
                   "  - Kaynak %s (doluluk: %d/%d) | tutan (%zu): [%s] | bekleyen (%zu): [%s]",
                   g->kaynak_adlari[r],
                   g->tamponlar[r].eleman_sayisi,
                   g->tamponlar[r].kapasite,
                   tutan_sayisi,
                   (tutan_sayisi > 0) ? tutanlar : "yok",
                   bekleyen_sayisi,
                   (bekleyen_sayisi > 0) ? bekleyenler : "yok");
    }
}

/*
 * Wait-for graph üzerinde 3 renkli DFS ile yönlü döngü arar.
 * Düğüm i -> j kenarı: i kilidini bekliyor, j aynı kilidi tutuyor.
 */
static bool wfg_dfs(const AnlikGoruntu *g,
                    int dugum,
                    int *renk,
                    int *yigin,
                    size_t *yigin_boyutu,
                    int *dongu,
                    size_t *dongu_boyutu) {
    renk[dugum] = 1; /* Gri: aktif DFS yolunda */
    yigin[(*yigin_boyutu)++] = dugum;

    const IsParcacigiIzleme *ip = &g->kayitlar[dugum];
    if (ip->durum == DURUM_KILIT_BEKLIYOR &&
        ip->beklenen_kaynak_indeks >= 0 &&
        (size_t)ip->beklenen_kaynak_indeks < g->kaynak_sayisi) {
        int r = ip->beklenen_kaynak_indeks;

        for (size_t hedef = 0; hedef < g->kayit_sayisi; hedef++) {
            if ((int)hedef == dugum) {
                continue;
            }
            if (!g->kayitlar[hedef].tutulan_kaynaklar[r]) {
                continue;
            }

            if (renk[hedef] == 1) {
                /* Döngü bulundu: yığında hedef'ten itibaren olan kısmı çıkar */
                size_t bas = 0;
                while (bas < *yigin_boyutu && yigin[bas] != (int)hedef) {
                    bas++;
                }
                *dongu_boyutu = 0;
                for (size_t k = bas; k < *yigin_boyutu; k++) {
                    dongu[(*dongu_boyutu)++] = yigin[k];
                }
                return true;
            }

            if (renk[hedef] == 0) {
                if (wfg_dfs(g, (int)hedef, renk, yigin, yigin_boyutu,
                            dongu, dongu_boyutu)) {
                    return true;
                }
            }
        }
    }

    (*yigin_boyutu)--;
    renk[dugum] = 2; /* Siyah: tamamlandı */
    return false;
}

static bool dongusel_bekleme_kontrol(KilitlenmeIzleyici *ki,
                                     const AnlikGoruntu *g,
                                     bool *dongude_mi) {
    int renk[MAKS_IS_PARCACIGI];
    int yigin[MAKS_IS_PARCACIGI];
    int dongu[MAKS_IS_PARCACIGI];
    size_t yigin_boyutu = 0;
    size_t dongu_boyutu = 0;

    memset(renk, 0, sizeof(renk));
    memset(dongude_mi, 0, g->kayit_sayisi * sizeof(bool));

    bool bulundu = false;
    for (size_t i = 0; i < g->kayit_sayisi; i++) {
        if (renk[i] == 0 && g->kayitlar[i].durum == DURUM_KILIT_BEKLIYOR) {
            if (wfg_dfs(g, (int)i, renk, yigin, &yigin_boyutu,
                        dongu, &dongu_boyutu)) {
                bulundu = true;
                break;
            }
        }
    }

    if (!bulundu || dongu_boyutu == 0) {
        ki->aktif_dongu_var = false;
        ki->aktif_dongu_imza[0] = '\0';
        return false;
    }

    for (size_t k = 0; k < dongu_boyutu; k++) {
        dongude_mi[dongu[k]] = true;
    }

    char imza[1024];
    imza_olustur(g, "WFG", dongu, dongu_boyutu, imza, sizeof(imza));

    /* Aynı kilitlenme olayı sürüyorsa tekrar sayma ve spam yapma */
    if (ki->aktif_dongu_var && strcmp(imza, ki->aktif_dongu_imza) == 0) {
        return true;
    }

    ki->aktif_dongu_var = true;
    metin_kopyala(ki->aktif_dongu_imza, sizeof(ki->aktif_dongu_imza), imza);
    ki->dongusel_kilitlenme_sayisi++;
    ki->toplam_kilitlenme_sayisi++;

    /* Döngü zinciri metnini hazırla */
    char zincir[512] = "";
    size_t konum = 0;
    for (size_t k = 0; k < dongu_boyutu; k++) {
        const IsParcacigiIzleme *ip = &g->kayitlar[dongu[k]];
        int y = snprintf(zincir + konum, sizeof(zincir) - konum,
                         "%s --(bekler: %s)--> ",
                         ip->id,
                         (ip->beklenen_kaynak[0] != '\0') ? ip->beklenen_kaynak : "?");
        if (y > 0 && (size_t)y < sizeof(zincir) - konum) {
            konum += (size_t)y;
        }
    }
    snprintf(zincir + konum, sizeof(zincir) - konum, "%s", g->kayitlar[dongu[0]].id);

    logger_yaz(ki->logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "=== KİLİTLENME TESPİT EDİLDİ (#%lu) ===",
               ki->toplam_kilitlenme_sayisi);
    logger_yaz(ki->logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "Tür: Döngüsel kaynak kilidi beklemesi (Wait-for Graph DFS)");
    logger_yaz(ki->logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "Döngü: %s", zincir);

    bloke_ve_cekisme_raporla(ki->logger, g);

    /*
     * Adil kurban seçimi (starvation önleme):
     * 1) Daha az kurban seçilmiş iş parçacığına öncelik ver (kurban_sayisi).
     * 2) Eşitse nanosaniye hassasiyetle en kısa süredir bekleyeni seç.
     * 3) Hâlâ eşitse sabit yüksek indeks yanlılığını önlemek için
     *    son_kurban_indeks'ten sonraki ilk adayı (round-robin) seç.
     */
    if (ki->kurtarma_etkin && ki->kaynak_kilitleri != NULL) {
        int kurban_idx = dongu[0];
        unsigned long en_az_kurban = g->kayitlar[kurban_idx].kurban_sayisi;
        uint64_t en_yeni_baslangic_ns = g->kayitlar[kurban_idx].durum_baslangic_ns;

        for (size_t k = 1; k < dongu_boyutu; k++) {
            int aday = dongu[k];
            unsigned long aday_kurban = g->kayitlar[aday].kurban_sayisi;
            uint64_t aday_baslangic_ns = g->kayitlar[aday].durum_baslangic_ns;

            bool daha_iyi = false;
            if (aday_kurban < en_az_kurban) {
                daha_iyi = true;
            } else if (aday_kurban == en_az_kurban) {
                if (aday_baslangic_ns > en_yeni_baslangic_ns) {
                    daha_iyi = true;
                } else if (aday_baslangic_ns == en_yeni_baslangic_ns &&
                           g->kayit_sayisi > 0) {
                    size_t n = g->kayit_sayisi;
                    size_t taban = (ki->son_kurban_indeks >= 0)
                                       ? (size_t)(ki->son_kurban_indeks + 1)
                                       : 0;
                    size_t aday_uzaklik = ((size_t)aday + n - (taban % n)) % n;
                    size_t mevcut_uzaklik = ((size_t)kurban_idx + n - (taban % n)) % n;
                    if (aday_uzaklik < mevcut_uzaklik) {
                        daha_iyi = true;
                    }
                }
            }

            if (daha_iyi) {
                kurban_idx = aday;
                en_az_kurban = aday_kurban;
                en_yeni_baslangic_ns = aday_baslangic_ns;
            }
        }

        ki->son_kurban_indeks = kurban_idx;

        int beklenen_r = g->kayitlar[kurban_idx].beklenen_kaynak_indeks;
        sync_kurban_isaretle(ki->izleme, kurban_idx);
        if (beklenen_r >= 0 && (size_t)beklenen_r < ki->tampon_sayisi) {
            sync_kaynak_kilit_uyandir(&ki->kaynak_kilitleri[beklenen_r]);
        }

        ki->kurtarma_sayisi++;
        logger_yaz(ki->logger, LOG_TUR_UYARI, "IZLEYICI",
                   "Kurtarma (#%lu): '%s' kurban seçildi (toplam kurban: %lu); "
                   "tuttuğu kilidi bırakıp yeniden deneyecek.",
                   ki->kurtarma_sayisi,
                   g->kayitlar[kurban_idx].id,
                   en_az_kurban + 1);
    }

    return true;
}

/*
 * Dolu/boş tampon bekleme kaynaklı kilitlenme kontrolü.
 * İlerleyebilen iş parçacıklarından geriye doğru sabit nokta (fixed-point)
 * yayılımı yapılır: bekleyenleri uyandırabilecek tüm iş parçacıkları da
 * bloke ise küme kilitlenme adayıdır.
 */
static void tampon_kilitlenme_kontrol(KilitlenmeIzleyici *ki,
                                      const AnlikGoruntu *g,
                                      const bool *dongude_mi) {
    bool ilerleyebilir[MAKS_IS_PARCACIGI];
    int girdi_indeks[MAKS_IS_PARCACIGI];
    int cikti_indeks[MAKS_IS_PARCACIGI];

    memset(ilerleyebilir, 0, sizeof(ilerleyebilir));

    /* İş parçacıklarının bağlı olduğu tampon indekslerini hazırla */
    for (size_t i = 0; i < g->kayit_sayisi; i++) {
        girdi_indeks[i] = kaynak_indeks_bul(g, ki->yap->is_parcaciklari[i].girdi_tampon);
        cikti_indeks[i] = kaynak_indeks_bul(g, ki->yap->is_parcaciklari[i].cikti_tampon);

        const IsParcacigiIzleme *ip = &g->kayitlar[i];

        if (ip->durum == DURUM_BASLAMADI ||
            ip->durum == DURUM_CALISIYOR ||
            ip->durum == DURUM_UYUYOR) {
            ilerleyebilir[i] = true;
            continue;
        }

        /*
         * Sinyal almış ama henüz uyanmamış iş parçacığı için yanlış pozitif
         * üretme: tampon doluluğu değiştiyse veya beklemeye girişten bu yana
         * karşı yönde işlem olduysa bu iş parçacığı ilerleyebilir sayılır.
         */
        if (ip->durum == DURUM_TAMPON_DOLU_BEKLIYOR &&
            ip->beklenen_kaynak_indeks >= 0 &&
            (size_t)ip->beklenen_kaynak_indeks < g->kaynak_sayisi) {
            const TamponGoruntusu *tg = &g->tamponlar[ip->beklenen_kaynak_indeks];
            if (tg->kapaniyor ||
                tg->eleman_sayisi < tg->kapasite ||
                tg->toplam_cikarilan != ip->bekleme_buffer_nesli) {
                ilerleyebilir[i] = true;
            }
        } else if (ip->durum == DURUM_TAMPON_BOS_BEKLIYOR &&
                   ip->beklenen_kaynak_indeks >= 0 &&
                   (size_t)ip->beklenen_kaynak_indeks < g->kaynak_sayisi) {
            const TamponGoruntusu *tg = &g->tamponlar[ip->beklenen_kaynak_indeks];
            if (tg->kapaniyor ||
                tg->eleman_sayisi > 0 ||
                tg->toplam_eklenen != ip->bekleme_buffer_nesli) {
                ilerleyebilir[i] = true;
            }
        }
    }

    /* Sabit nokta yayılımı: uyandırıcısı ilerleyebilen bekleyen de ilerleyebilir */
    bool degisti = true;
    while (degisti) {
        degisti = false;

        for (size_t i = 0; i < g->kayit_sayisi; i++) {
            if (ilerleyebilir[i]) {
                continue;
            }

            const IsParcacigiIzleme *ip = &g->kayitlar[i];
            int r = ip->beklenen_kaynak_indeks;

            if (ip->durum == DURUM_TAMPON_DOLU_BEKLIYOR && r >= 0) {
                /* Dolu tamponu boşaltabilecek (tüketici/ara) bir uyandırıcı var mı? */
                for (size_t w = 0; w < g->kayit_sayisi; w++) {
                    if (girdi_indeks[w] == r && ilerleyebilir[w]) {
                        ilerleyebilir[i] = true;
                        degisti = true;
                        break;
                    }
                }
            } else if (ip->durum == DURUM_TAMPON_BOS_BEKLIYOR && r >= 0) {
                /* Boş tampona veri koyabilecek (üretici/ara) bir uyandırıcı var mı? */
                for (size_t w = 0; w < g->kayit_sayisi; w++) {
                    if (cikti_indeks[w] == r && ilerleyebilir[w]) {
                        ilerleyebilir[i] = true;
                        degisti = true;
                        break;
                    }
                }
            } else if (ip->durum == DURUM_KILIT_BEKLIYOR && r >= 0 && !dongude_mi[i]) {
                bool tutan_var = false;
                bool hepsi_ilerler = true;
                for (size_t h = 0; h < g->kayit_sayisi; h++) {
                    if ((int)h != (int)i && g->kayitlar[h].tutulan_kaynaklar[r]) {
                        tutan_var = true;
                        if (!ilerleyebilir[h]) {
                            hepsi_ilerler = false;
                            break;
                        }
                    }
                }
                if (!tutan_var || hepsi_ilerler) {
                    ilerleyebilir[i] = true;
                    degisti = true;
                }
            }
        }
    }

    /* Döngüsel kilit dışında kalan ve dolu/boş tamponda ilerleyemeyenleri topla */
    int kume[MAKS_IS_PARCACIGI];
    size_t kume_sayisi = 0;

    for (size_t i = 0; i < g->kayit_sayisi; i++) {
        if (dongude_mi[i]) {
            continue;
        }
        IsParcacigiDurumu d = g->kayitlar[i].durum;
        if ((d == DURUM_TAMPON_DOLU_BEKLIYOR || d == DURUM_TAMPON_BOS_BEKLIYOR) &&
            !ilerleyebilir[i]) {
            kume[kume_sayisi++] = (int)i;
        }
    }

    if (kume_sayisi == 0) {
        ki->aktif_tampon_var = false;
        ki->aktif_tampon_imza[0] = '\0';
        ki->tampon_onay_sayaci = 0;
        ki->beklenen_tampon_imza[0] = '\0';
        return;
    }

    char imza[1024];
    imza_olustur(g, "TAMPON", kume, kume_sayisi, imza, sizeof(imza));

    /* Aynı olay hâlâ sürüyorsa tekrar sayma */
    if (ki->aktif_tampon_var && strcmp(imza, ki->aktif_tampon_imza) == 0) {
        return;
    }

    /* Geçici anlık kaymaları elemek için art arda onay_esigi tarama bekle */
    if (strcmp(imza, ki->beklenen_tampon_imza) == 0) {
        ki->tampon_onay_sayaci++;
    } else {
        metin_kopyala(ki->beklenen_tampon_imza, sizeof(ki->beklenen_tampon_imza), imza);
        ki->tampon_onay_sayaci = 1;
    }

    if (ki->tampon_onay_sayaci < ki->onay_esigi) {
        return;
    }

    ki->aktif_tampon_var = true;
    metin_kopyala(ki->aktif_tampon_imza, sizeof(ki->aktif_tampon_imza), imza);
    ki->tampon_kilitlenme_sayisi++;
    ki->toplam_kilitlenme_sayisi++;

    char uyeler[512] = "";
    size_t konum = 0;
    for (size_t k = 0; k < kume_sayisi; k++) {
        int y = snprintf(uyeler + konum, sizeof(uyeler) - konum,
                         "%s%s", (k > 0) ? ", " : "",
                         g->kayitlar[kume[k]].id);
        if (y > 0 && (size_t)y < sizeof(uyeler) - konum) {
            konum += (size_t)y;
        }
    }

    logger_yaz(ki->logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "=== KİLİTLENME TESPİT EDİLDİ (#%lu) ===",
               ki->toplam_kilitlenme_sayisi);
    logger_yaz(ki->logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "Tür: Dolu/boş tampon bekleme kilitlenmesi");
    logger_yaz(ki->logger, LOG_TUR_DEADLOCK, "IZLEYICI",
               "Bloke küme (%zu): [%s]", kume_sayisi, uyeler);

    bloke_ve_cekisme_raporla(ki->logger, g);

    if (ki->kurtarma_etkin) {
        logger_yaz(ki->logger, LOG_TUR_UYARI, "IZLEYICI",
                   "Bilgi: Veri bütünlüğünü korumak için otomatik kurtarma yalnızca "
                   "kaynak kilidi kilitlenmelerinde uygulanır.");
    }
}

/* Tutarlı anlık görüntüyü alır (önce izleme tablosu, sonra tampon sayaçları) */
static bool anlik_goruntu_al(KilitlenmeIzleyici *ki, AnlikGoruntu *g) {
    memset(g, 0, sizeof(*g));

    if (!izleme_tum_kayitlari_al(ki->izleme,
                                 g->kayitlar, &g->kayit_sayisi,
                                 g->kaynak_adlari, &g->kaynak_sayisi)) {
        return false;
    }

    for (size_t r = 0; r < ki->tampon_sayisi && r < MAKS_TAMPON; r++) {
        if (!tampon_goruntusu_al(&ki->tamponlar[r], &g->tamponlar[r])) {
            return false;
        }
    }

    g->zaman_ms = monotonik_simdi_ms();
    return true;
}

static void *izleyici_dongusu(void *arg) {
    KilitlenmeIzleyici *ki = (KilitlenmeIzleyici *)arg;

    logger_yaz(ki->logger, LOG_TUR_BILGI, "IZLEYICI",
               "Kilitlenme izleyicisi başlatıldı (tarama: %d ms, kurtarma: %s).",
               ki->tarama_araligi_ms,
               ki->kurtarma_etkin ? "etkin" : "kapalı");

    pthread_mutex_lock(&ki->durdur_kilit);
    while (!ki->durdur_istendi) {
        struct timespec son_zaman;
        clock_gettime(CLOCK_REALTIME, &son_zaman);
        son_zaman.tv_sec += ki->tarama_araligi_ms / 1000;
        son_zaman.tv_nsec += (long)(ki->tarama_araligi_ms % 1000) * 1000000L;
        if (son_zaman.tv_nsec >= 1000000000L) {
            son_zaman.tv_sec += 1;
            son_zaman.tv_nsec -= 1000000000L;
        }

        pthread_cond_timedwait(&ki->durdur_kosul, &ki->durdur_kilit, &son_zaman);
        if (ki->durdur_istendi) {
            break;
        }
        pthread_mutex_unlock(&ki->durdur_kilit);

        /* Taramayı kilit dışında gerçekleştir */
        AnlikGoruntu goruntu;
        if (anlik_goruntu_al(ki, &goruntu)) {
            ki->tarama_sayisi++;

            size_t bloke_sayisi = 0;
            for (size_t i = 0; i < goruntu.kayit_sayisi; i++) {
                if (bloke_durumda_mi(goruntu.kayitlar[i].durum)) {
                    bloke_sayisi++;
                }
            }
            if (bloke_sayisi > ki->maks_bloke_is_parcacigi) {
                ki->maks_bloke_is_parcacigi = bloke_sayisi;
            }

            bool dongude_mi[MAKS_IS_PARCACIGI];
            (void)dongusel_bekleme_kontrol(ki, &goruntu, dongude_mi);
            tampon_kilitlenme_kontrol(ki, &goruntu, dongude_mi);
        }

        pthread_mutex_lock(&ki->durdur_kilit);
    }
    pthread_mutex_unlock(&ki->durdur_kilit);

    logger_yaz(ki->logger, LOG_TUR_BILGI, "IZLEYICI",
               "Kilitlenme izleyicisi durduruldu (tarama: %lu, tespit: %lu).",
               ki->tarama_sayisi, ki->toplam_kilitlenme_sayisi);
    return NULL;
}

bool kilitlenme_izleyici_baslat(KilitlenmeIzleyici *ki,
                                const Yapilandirma *yap,
                                IzlemeYoneticisi *izleme,
                                SinirliTampon *tamponlar,
                                size_t tampon_sayisi,
                                KaynakKilidi *kaynak_kilitleri,
                                Logger *logger,
                                bool kurtarma_etkin,
                                int tarama_araligi_ms) {
    if (ki == NULL || yap == NULL || izleme == NULL || tamponlar == NULL) {
        return false;
    }

    memset(ki, 0, sizeof(*ki));
    ki->yap = yap;
    ki->izleme = izleme;
    ki->tamponlar = tamponlar;
    ki->tampon_sayisi = tampon_sayisi;
    ki->kaynak_kilitleri = kaynak_kilitleri;
    ki->logger = logger;
    ki->kurtarma_etkin = kurtarma_etkin;
    ki->tarama_araligi_ms = (tarama_araligi_ms > 0) ? tarama_araligi_ms : VARSAYILAN_TARAMA_MS;
    ki->onay_esigi = TAMPON_ONAY_ESIGI;
    ki->son_kurban_indeks = -1;

    if (pthread_mutex_init(&ki->durdur_kilit, NULL) != 0) {
        return false;
    }

    if (pthread_cond_init(&ki->durdur_kosul, NULL) != 0) {
        pthread_mutex_destroy(&ki->durdur_kilit);
        return false;
    }

    if (pthread_create(&ki->is_parcacigi, NULL, izleyici_dongusu, ki) != 0) {
        pthread_cond_destroy(&ki->durdur_kosul);
        pthread_mutex_destroy(&ki->durdur_kilit);
        return false;
    }

    ki->calisiyor = true;
    return true;
}

void kilitlenme_izleyici_durdur(KilitlenmeIzleyici *ki) {
    if (ki == NULL || !ki->calisiyor) {
        return;
    }

    pthread_mutex_lock(&ki->durdur_kilit);
    ki->durdur_istendi = true;
    pthread_cond_broadcast(&ki->durdur_kosul);
    pthread_mutex_unlock(&ki->durdur_kilit);

    pthread_join(ki->is_parcacigi, NULL);
    pthread_cond_destroy(&ki->durdur_kosul);
    pthread_mutex_destroy(&ki->durdur_kilit);
    ki->calisiyor = false;
}

void kilitlenme_ozeti_yazdir(const KilitlenmeIzleyici *ki, double sure_sn) {
    if (ki == NULL) {
        return;
    }

    double dakikalik_siklik = 0.0;
    if (sure_sn > 0.0) {
        dakikalik_siklik = ((double)ki->toplam_kilitlenme_sayisi * 60.0) / sure_sn;
    }

    printf("\nKilitlenme (Deadlock) Analizi:\n");
    printf("  Toplam tarama sayısı                : %lu\n", ki->tarama_sayisi);
    printf("  Döngüsel kilit kilitlenmesi         : %lu\n", ki->dongusel_kilitlenme_sayisi);
    printf("  Tampon bekleme kilitlenmesi         : %lu\n", ki->tampon_kilitlenme_sayisi);
    printf("  Toplam benzersiz kilitlenme         : %lu\n", ki->toplam_kilitlenme_sayisi);
    printf("  Kilitlenme sıklığı (olay/dk)        : %.2f\n", dakikalik_siklik);
    printf("  Otomatik kurtarma (kurban) sayısı   : %lu\n", ki->kurtarma_sayisi);
    printf("  En yüksek eşzamanlı bloke iş parç.  : %zu\n", ki->maks_bloke_is_parcacigi);
}
