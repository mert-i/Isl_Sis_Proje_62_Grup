#define _POSIX_C_SOURCE 200809L

#include "common/buffer.h"
#include "common/config.h"
#include "common/deadlock.h"
#include "common/logger.h"
#include "common/metrics.h"
#include "common/sync.h"
#include "common/task.h"
#include "common/utils.h"
#include "consumer.h"
#include "producer.h"

#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* Komut satırı argümanı verilmezse kullanılacak varsayılan dosya */
#define VARSAYILAN_YAPILANDIRMA "configs/ornek.txt"

/* SIGINT/SIGTERM yakalandığında temiz kapanış için kullanılır */
static volatile sig_atomic_t g_kesme_alindi = 0;

static void sinyal_yakala(int sinyal) {
    (void)sinyal;
    g_kesme_alindi = 1;
}

static void sinyal_isleyicilerini_kur(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sinyal_yakala;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

static void kullanim_yazdir(const char *program_adi) {
    printf("Kullanım: %s [seçenekler] [yapilandirma_dosyasi]\n\n", program_adi);
    printf("Seçenekler:\n");
    printf("  -v, --log-seviyesi <seviye>  0/sessiz, 1/normal (varsayılan), 2/detay\n");
    printf("  -l, --log-dosya <yol|yok>    Log dosya yolu (varsayılan: logs/simulasyon_*.log)\n");
    printf("  -c, --csv <yol>              Performans metriklerini CSV dosyasına kaydeder\n");
    printf("  -h, --help                   Bu yardım mesajını gösterir\n\n");
    printf("Örnekler:\n");
    printf("  %s configs/ornek.txt\n", program_adi);
    printf("  %s -v 2 configs/ornek.txt\n", program_adi);
    printf("  %s -v 0 -c logs/deney3.csv configs/deney3.txt\n", program_adi);
}

/* Tampon dizisinde ada göre arama yapar; bulunamazsa NULL döndürür */
static SinirliTampon *tampon_bul_ptr(SinirliTampon *tamponlar,
                                     size_t tampon_sayisi,
                                     const char *ad) {
    for (size_t i = 0; i < tampon_sayisi; i++) {
        if (strcmp(tamponlar[i].ad, ad) == 0) {
            return &tamponlar[i];
        }
    }
    return NULL;
}

/* Simülasyon sonunda özet istatistik ve tutarlılık doğrulamasını yazdırır */
static bool ozet_yazdir_ve_dogrula(const Yapilandirma *yap,
                                   const SinirliTampon *tamponlar,
                                   const IsParcacigiGorevi *gorevler) {
    unsigned long toplam_uretilen = 0;
    unsigned long toplam_tuketilen = 0;
    unsigned long saf_uretilen = 0;
    unsigned long saf_tuketilen = 0;
    unsigned long toplam_elde_kalan = 0;
    unsigned long toplam_tampon_kalan = 0;
    bool tutarli = true;

    printf("\n=== Simülasyon Özeti ===\n");
    printf("İş Parçacığı İstatistikleri:\n");
    printf("  %-6s | %-16s | %10s | %10s | %10s\n",
           "Kimlik", "Tür", "Üretilen", "Tüketilen", "Elde Kalan");
    printf("  -------+------------------+------------+------------+-----------\n");

    for (size_t i = 0; i < yap->is_parcacigi_sayisi; i++) {
        const IsParcacigiGorevi *g = &gorevler[i];
        printf("  %-6s | %-16s | %10lu | %10lu | %10lu\n",
               g->bilgi->id,
               is_parcacigi_turu_metni(g->bilgi->tur),
               g->uretilen,
               g->tuketilen,
               g->elinde_oge);

        toplam_uretilen += g->uretilen;
        toplam_tuketilen += g->tuketilen;
        toplam_elde_kalan += g->elinde_oge;

        if (g->bilgi->tur == TUR_URETICI) {
            saf_uretilen += g->uretilen;
        } else if (g->bilgi->tur == TUR_TUKETICI) {
            saf_tuketilen += g->tuketilen;
        } else {
            /* Her tüketici-üretici için: tüketilen == üretilen + elde kalan */
            if (g->tuketilen != g->uretilen + g->elinde_oge) {
                tutarli = false;
            }
        }
    }

    printf("\nTampon İstatistikleri:\n");
    printf("  %-6s | %8s | %10s | %10s | %10s | %s\n",
           "Tampon", "Kapasite", "Eklenen", "Çıkarılan", "Kalan", "Durum");
    printf("  -------+----------+------------+------------+------------+--------\n");

    for (size_t i = 0; i < yap->tampon_sayisi; i++) {
        const SinirliTampon *t = &tamponlar[i];
        unsigned long kalan = (unsigned long)t->eleman_sayisi;
        bool tampon_tutarli = (t->toplam_eklenen == t->toplam_cikarilan + kalan);
        if (!tampon_tutarli) {
            tutarli = false;
        }

        toplam_tampon_kalan += kalan;
        printf("  %-6s | %8d | %10lu | %10lu | %10lu | %s\n",
               t->ad,
               t->kapasite,
               t->toplam_eklenen,
               t->toplam_cikarilan,
               kalan,
               tampon_tutarli ? "TUTARLI" : "HATALI");
    }

    /* Sistem geneli korunum denklemleri */
    bool toplam_esit = (toplam_uretilen == toplam_tuketilen + toplam_tampon_kalan);
    bool saf_esit = (saf_uretilen == saf_tuketilen + toplam_tampon_kalan + toplam_elde_kalan);
    if (!toplam_esit || !saf_esit) {
        tutarli = false;
    }

    printf("\nTutarlılık Kontrolü:\n");
    printf("  Toplam üretilen (P + R)             : %lu\n", toplam_uretilen);
    printf("  Toplam tüketilen (C + R) + kalan    : %lu (%lu + %lu)\n",
           toplam_tuketilen + toplam_tampon_kalan,
           toplam_tuketilen, toplam_tampon_kalan);
    printf("  Saf üretilen (P)                    : %lu\n", saf_uretilen);
    printf("  Saf tüketilen (C) + tampon + elde   : %lu (%lu + %lu + %lu)\n",
           saf_tuketilen + toplam_tampon_kalan + toplam_elde_kalan,
           saf_tuketilen, toplam_tampon_kalan, toplam_elde_kalan);
    printf("  Sonuç: %s\n", tutarli ? "TUTARLI (kayıp/çift öğe yok)" : "TUTARSIZ!");

    return tutarli;
}

int main(int argc, char *argv[]) {
    const char *dosya_yolu = VARSAYILAN_YAPILANDIRMA;
    bool dosya_verildi = false;
    LogSeviyesi log_seviyesi = LOG_SEVIYE_NORMAL;
    const char *log_dosya_yolu = NULL;
    const char *csv_dosya_yolu = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            kullanim_yazdir(argv[0]);
            return 0;
        }
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--log-seviyesi") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Hata: '%s' seçeneği bir değer gerektirir.\n", argv[i]);
                return 1;
            }
            if (!log_seviyesi_ayristir(argv[++i], &log_seviyesi)) {
                fprintf(stderr,
                        "Hata: Geçersiz log seviyesi '%s'. Geçerli: 0/sessiz, 1/normal, 2/detay.\n",
                        argv[i]);
                return 1;
            }
            continue;
        }
        if (strcmp(argv[i], "-l") == 0 || strcmp(argv[i], "--log-dosya") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Hata: '%s' seçeneği bir dosya yolu gerektirir.\n", argv[i]);
                return 1;
            }
            log_dosya_yolu = argv[++i];
            continue;
        }
        if (strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--csv") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Hata: '%s' seçeneği bir dosya yolu gerektirir.\n", argv[i]);
                return 1;
            }
            csv_dosya_yolu = argv[++i];
            continue;
        }
        if (argv[i][0] == '-') {
            fprintf(stderr, "Hata: Bilinmeyen seçenek '%s'. Yardım için --help kullanın.\n", argv[i]);
            return 1;
        }
        if (dosya_verildi) {
            fprintf(stderr, "Hata: Birden fazla yapılandırma dosyası verilemez ('%s').\n", argv[i]);
            return 1;
        }
        dosya_yolu = argv[i];
        dosya_verildi = true;
    }

    Yapilandirma yap;
    char hata_mesaji[512];

    if (!yapilandirma_yukle(dosya_yolu, &yap, hata_mesaji, sizeof(hata_mesaji))) {
        fprintf(stderr, "Hata: %s\n", hata_mesaji);
        return 1;
    }

    yapilandirma_yazdir(&yap);
    printf("\nLog seviyesi: %s\n", log_seviyesi_metni(log_seviyesi));

    Logger logger;
    if (!logger_baslat(&logger, log_seviyesi, true, log_dosya_yolu,
                       hata_mesaji, sizeof(hata_mesaji))) {
        fprintf(stderr, "Hata: %s\n", hata_mesaji);
        return 1;
    }

    if (logger.dosya != NULL) {
        printf("Log dosyası: %s\n\n", logger.dosya_yolu);
    } else {
        printf("Log dosyası: kapalı\n\n");
    }

    IzlemeYoneticisi izleme;
    if (!izleme_baslat(&izleme, &yap, &logger)) {
        fprintf(stderr, "Hata: İzleme yöneticisi başlatılamadı.\n");
        logger_kapat(&logger);
        return 1;
    }

    SinirliTampon tamponlar[MAKS_TAMPON];
    size_t acilan_tampon = 0;
    for (size_t i = 0; i < yap.tampon_sayisi; i++) {
        if (!tampon_baslat(&tamponlar[i], (int)i,
                           yap.tamponlar[i].ad,
                           yap.tamponlar[i].boyut)) {
            fprintf(stderr, "Hata: '%s' tamponu başlatılamadı.\n", yap.tamponlar[i].ad);
            for (size_t j = 0; j < acilan_tampon; j++) {
                tampon_yok_et(&tamponlar[j]);
            }
            izleme_kapat(&izleme);
            logger_kapat(&logger);
            return 1;
        }
        acilan_tampon++;
    }

    /* Deney 3 (kilit_testi:1) için kesilebilir kaynak kilitlerini oluştur */
    KaynakKilidi kaynak_kilitleri[MAKS_TAMPON];
    size_t acilan_kilit = 0;
    if (yap.kilit_testi_etkin) {
        for (size_t i = 0; i < yap.tampon_sayisi; i++) {
            if (!kaynak_kilidi_baslat(&kaynak_kilitleri[i], (int)i, yap.tamponlar[i].ad)) {
                fprintf(stderr, "Hata: '%s' kaynak kilidi başlatılamadı.\n", yap.tamponlar[i].ad);
                for (size_t j = 0; j < acilan_kilit; j++) {
                    kaynak_kilidi_yok_et(&kaynak_kilitleri[j]);
                }
                for (size_t j = 0; j < acilan_tampon; j++) {
                    tampon_yok_et(&tamponlar[j]);
                }
                izleme_kapat(&izleme);
                logger_kapat(&logger);
                return 1;
            }
            acilan_kilit++;
        }
    }

    atomic_bool kapanis_istendi;
    atomic_init(&kapanis_istendi, false);

    atomic_int veri_sayaci;
    atomic_init(&veri_sayaci, 0);

    IsParcacigiGorevi gorevler[MAKS_IS_PARCACIGI];
    pthread_t tidler[MAKS_IS_PARCACIGI];
    memset(gorevler, 0, sizeof(gorevler));

    sinyal_isleyicilerini_kur();

    logger_yaz(&logger, LOG_TUR_BILGI, "SISTEM",
               "Simülasyon başlatılıyor (süre: %d sn, tampon: %zu, iş parçacığı: %zu).",
               yap.calisma_suresi_sn, yap.tampon_sayisi, yap.is_parcacigi_sayisi);

    long baslangic_ms = monotonik_simdi_ms();
    uint64_t olcum_baslangic_ns = monotonik_simdi_ns();
    struct rusage cpu_baslangic;
    metrik_cpu_al(&cpu_baslangic);

    size_t olusturulan_ip = 0;
    bool baslatma_hatasi = false;

    for (size_t i = 0; i < yap.is_parcacigi_sayisi; i++) {
        const IsParcacigiBilgisi *bilgi = &yap.is_parcaciklari[i];
        IsParcacigiGorevi *gorev = &gorevler[i];

        gorev->ip_indeks = (int)i;
        gorev->bilgi = bilgi;
        gorev->izleme = &izleme;
        gorev->logger = &logger;
        gorev->kapanis_istendi = &kapanis_istendi;
        gorev->veri_sayaci = &veri_sayaci;

        if (bilgi->girdi_tampon[0] != '\0') {
            gorev->girdi = tampon_bul_ptr(tamponlar, yap.tampon_sayisi, bilgi->girdi_tampon);
        }
        if (bilgi->cikti_tampon[0] != '\0') {
            gorev->cikti = tampon_bul_ptr(tamponlar, yap.tampon_sayisi, bilgi->cikti_tampon);
        }

        /*
         * kilit_testi:1 ise ilk iki tamponun kilitleri iş parçacığının birincil
         * tamponuna göre zıt sırada atanır (A->B veya B->A).
         */
        if (yap.kilit_testi_etkin && acilan_kilit >= 2) {
            SinirliTampon *birincil = (gorev->cikti != NULL) ? gorev->cikti : gorev->girdi;
            gorev->kilit_testi_etkin = true;
            if (birincil != NULL && birincil->indeks == 0) {
                gorev->ilk_kilit = &kaynak_kilitleri[0];
                gorev->ikinci_kilit = &kaynak_kilitleri[1];
            } else {
                gorev->ilk_kilit = &kaynak_kilitleri[1];
                gorev->ikinci_kilit = &kaynak_kilitleri[0];
            }
        }

        void *(*islev)(void *) = NULL;
        if (bilgi->tur == TUR_URETICI) {
            islev = uretici_calistir;
        } else if (bilgi->tur == TUR_TUKETICI) {
            islev = tuketici_calistir;
        } else {
            islev = tuketici_uretici_calistir;
        }

        if (pthread_create(&tidler[i], NULL, islev, gorev) != 0) {
            logger_yaz(&logger, LOG_TUR_HATA, "SISTEM",
                       "'%s' iş parçacığı oluşturulamadı.", bilgi->id);
            baslatma_hatasi = true;
            break;
        }
        olusturulan_ip++;
    }

    KilitlenmeIzleyici ki;
    bool izleyici_hazir = false;
    if (!baslatma_hatasi) {
        izleyici_hazir = kilitlenme_izleyici_baslat(
            &ki,
            &yap,
            &izleme,
            tamponlar,
            acilan_tampon,
            yap.kilit_testi_etkin ? kaynak_kilitleri : NULL,
            &logger,
            yap.kurtarma_etkin,
            VARSAYILAN_TARAMA_MS);

        if (!izleyici_hazir) {
            logger_yaz(&logger, LOG_TUR_UYARI, "SISTEM",
                       "Kilitlenme izleyicisi başlatılamadı; tespit devre dışı.");
        }

        long hedef_sure_ms = (long)yap.calisma_suresi_sn * 1000L;

        while (!g_kesme_alindi) {
            long gecen_ms = monotonik_simdi_ms() - baslangic_ms;
            if (gecen_ms >= hedef_sure_ms) {
                break;
            }
            long kalan_ms = hedef_sure_ms - gecen_ms;
            sleep_ms((kalan_ms > 50) ? 50 : (int)kalan_ms);
        }

        if (g_kesme_alindi) {
            logger_yaz(&logger, LOG_TUR_UYARI, "SISTEM",
                       "Kesme sinyali alındı; temiz kapanış başlatılıyor.");
        } else {
            logger_yaz(&logger, LOG_TUR_BILGI, "SISTEM",
                       "Çalışma süresi (%d sn) doldu; temiz kapanış başlatılıyor.",
                       yap.calisma_suresi_sn);
        }
    }

    /* Önce izleyiciyi durdur ki kapanış sırasında sahte kilitlenme üretmesin */
    if (izleyici_hazir) {
        kilitlenme_izleyici_durdur(&ki);
    }

    /* Ortak kapanış bayrağını kaldır, ardından tüm tampon ve kilitleri uyandır */
    atomic_store(&kapanis_istendi, true);
    for (size_t i = 0; i < acilan_tampon; i++) {
        tampon_kapatma_uyandir(&tamponlar[i]);
    }
    for (size_t i = 0; i < acilan_kilit; i++) {
        sync_kaynak_kilit_kapatma_uyandir(&kaynak_kilitleri[i]);
    }

    /* Başlatılan tüm iş parçacıklarını bekle */
    for (size_t i = 0; i < olusturulan_ip; i++) {
        pthread_join(tidler[i], NULL);
    }

    uint64_t olcum_bitis_ns = monotonik_simdi_ns();
    struct rusage cpu_bitis;
    metrik_cpu_al(&cpu_bitis);

    logger_yaz(&logger, LOG_TUR_BILGI, "SISTEM",
               "Tüm iş parçacıkları (%zu) temiz biçimde sonlandı.", olusturulan_ip);

    bool tutarli = true;
    bool csv_ok = true;
    if (!baslatma_hatasi) {
        tutarli = ozet_yazdir_ve_dogrula(&yap, tamponlar, gorevler);

        /*
         * Her iki tabloda kilitlenme sıklığının aynı süre tabanıyla
         * hesaplanması için önce metrikler (olcum_bitis_ns - olcum_baslangic_ns)
         * hesaplanır ve aynı sure_sn kilitlenme özetine aktarılır.
         */
        PerformansMetrikleri metrikler;
        metrikleri_hesapla(&metrikler,
                           &yap,
                           tamponlar,
                           gorevler,
                           &izleme,
                           izleyici_hazir ? &ki : NULL,
                           izleyici_hazir,
                           olcum_baslangic_ns,
                           olcum_bitis_ns,
                           &cpu_baslangic,
                           &cpu_bitis);

        if (izleyici_hazir) {
            kilitlenme_ozeti_yazdir(&ki, metrikler.sure_sn);
        }

        metrikleri_yazdir(&metrikler);

        if (csv_dosya_yolu != NULL) {
            if (metrikleri_csv_yaz(&metrikler, csv_dosya_yolu,
                                   hata_mesaji, sizeof(hata_mesaji))) {
                printf("\nMetrikler CSV dosyasına kaydedildi: %s\n", csv_dosya_yolu);
            } else {
                fprintf(stderr, "Hata: %s\n", hata_mesaji);
                csv_ok = false;
            }
        }
    }

    for (size_t i = 0; i < acilan_kilit; i++) {
        kaynak_kilidi_yok_et(&kaynak_kilitleri[i]);
    }
    for (size_t i = 0; i < acilan_tampon; i++) {
        tampon_yok_et(&tamponlar[i]);
    }
    izleme_kapat(&izleme);
    logger_kapat(&logger);

    return (!baslatma_hatasi && tutarli && csv_ok) ? 0 : 1;
}
