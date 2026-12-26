#define _POSIX_C_SOURCE 200809L

#include "common/metrics.h"
#include "common/utils.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/* Nanosaniyeyi milisaniyeye çevirir */
static double ns_to_ms(uint64_t ns) {
    return (double)ns / 1000000.0;
}

/* İki timeval arasındaki farkı saniye cinsinden döndürür */
static double timeval_fark_sn(const struct timeval *bas, const struct timeval *son) {
    double bas_sn = (double)bas->tv_sec + (double)bas->tv_usec / 1000000.0;
    double son_sn = (double)son->tv_sec + (double)son->tv_usec / 1000000.0;
    return (son_sn >= bas_sn) ? (son_sn - bas_sn) : 0.0;
}

/* CSV dosyası için üst dizin belirtilmişse oluşturmayı dener */
static void ust_dizin_olustur_gerekirse(const char *dosya_yolu) {
    const char *son_bolu = strrchr(dosya_yolu, '/');
    if (son_bolu == NULL || son_bolu == dosya_yolu) {
        return;
    }

    size_t uzunluk = (size_t)(son_bolu - dosya_yolu);
    char dizin[256];
    if (uzunluk >= sizeof(dizin)) {
        return;
    }

    memcpy(dizin, dosya_yolu, uzunluk);
    dizin[uzunluk] = '\0';
    (void)mkdir(dizin, 0755);
}

void metrik_cpu_al(struct rusage *hedef) {
    if (hedef == NULL) {
        return;
    }
    memset(hedef, 0, sizeof(*hedef));
    (void)getrusage(RUSAGE_SELF, hedef);
}

void metrikleri_hesapla(PerformansMetrikleri *m,
                        const Yapilandirma *yap,
                        const SinirliTampon *tamponlar,
                        const IsParcacigiGorevi *gorevler,
                        IzlemeYoneticisi *izleme,
                        const KilitlenmeIzleyici *ki,
                        bool izleyici_hazir,
                        uint64_t baslangic_ns,
                        uint64_t bitis_ns,
                        const struct rusage *cpu_baslangic,
                        const struct rusage *cpu_bitis) {
    if (m == NULL || yap == NULL || tamponlar == NULL || gorevler == NULL) {
        return;
    }

    memset(m, 0, sizeof(*m));

    uint64_t sure_ns = (bitis_ns > baslangic_ns) ? (bitis_ns - baslangic_ns) : 0;
    m->sure_sn = (double)sure_ns / 1000000000.0;

    /* Tampon bazlı verim ve öğe bekleme süresi */
    uint64_t genel_oge_bekleme_ns = 0;
    unsigned long genel_oge_sayisi = 0;

    m->tampon_sayisi = yap->tampon_sayisi;
    for (size_t i = 0; i < yap->tampon_sayisi; i++) {
        const SinirliTampon *t = &tamponlar[i];
        TamponMetrik *tm = &m->tamponlar[i];

        metin_kopyala(tm->ad, sizeof(tm->ad), t->ad);
        tm->kapasite = t->kapasite;
        tm->eklenen = t->toplam_eklenen;
        tm->cikarilan = t->toplam_cikarilan;
        tm->kalan = (unsigned long)t->eleman_sayisi;
        tm->oge_bekleme_sayisi = t->oge_bekleme_sayisi;

        if (m->sure_sn > 0.0) {
            tm->verim_oge_sn = (double)t->toplam_cikarilan / m->sure_sn;
        }
        if (t->oge_bekleme_sayisi > 0) {
            tm->ort_tampon_bekleme_ms = ns_to_ms(t->toplam_oge_bekleme_ns) /
                                        (double)t->oge_bekleme_sayisi;
        }

        m->toplam_eklenen += tm->eklenen;
        m->toplam_cikarilan += tm->cikarilan;
        m->toplam_kalan += tm->kalan;
        genel_oge_bekleme_ns += t->toplam_oge_bekleme_ns;
        genel_oge_sayisi += t->oge_bekleme_sayisi;
    }

    if (m->sure_sn > 0.0) {
        m->toplam_verim_oge_sn = (double)m->toplam_cikarilan / m->sure_sn;
    }
    if (genel_oge_sayisi > 0) {
        m->genel_ort_tampon_bekleme_ms = ns_to_ms(genel_oge_bekleme_ns) /
                                         (double)genel_oge_sayisi;
    }

    /* İş parçacığı bazlı bloke ve işlem başına bekleme süreleri */
    IsParcacigiIzleme izleme_kopya[MAKS_IS_PARCACIGI];
    size_t izleme_sayisi = 0;
    bool izleme_ok = izleme_tum_kayitlari_al(izleme, izleme_kopya, &izleme_sayisi,
                                             NULL, NULL);

    unsigned long genel_islem_sayisi = 0;
    uint64_t genel_kilit_ns = 0;
    uint64_t genel_dolu_ns = 0;
    uint64_t genel_bos_ns = 0;

    m->is_parcacigi_sayisi = yap->is_parcacigi_sayisi;
    for (size_t i = 0; i < yap->is_parcacigi_sayisi; i++) {
        const IsParcacigiGorevi *g = &gorevler[i];
        IsParcacigiMetrik *im = &m->is_parcaciklari[i];

        metin_kopyala(im->id, sizeof(im->id), g->bilgi->id);
        im->tur = g->bilgi->tur;
        im->uretilen = g->uretilen;
        im->tuketilen = g->tuketilen;
        im->elinde_oge = g->elinde_oge;
        im->islem_sayisi = g->uretilen + g->tuketilen;

        if (g->bilgi->tur == TUR_TUKETICI) {
            m->saf_tuketilen += g->tuketilen;
        }

        uint64_t kilit_ns = 0;
        uint64_t dolu_ns = 0;
        uint64_t bos_ns = 0;

        if (izleme_ok && i < izleme_sayisi) {
            const IsParcacigiIzleme *k = &izleme_kopya[i];
            kilit_ns = k->kilit_bloke_ns;
            dolu_ns = k->dolu_bloke_ns;
            bos_ns = k->bos_bloke_ns;
            im->bekleme_olay_sayisi = k->kilit_bekleme_sayisi +
                                      k->dolu_bekleme_sayisi +
                                      k->bos_bekleme_sayisi;

            /*
             * Ek güvence: kapanış anında hâlâ bekleme durumunda kalan bir kayıt
             * varsa bitis_ns'e kadar geçen bloke süresini de dahil et.
             */
            if (bitis_ns > k->durum_baslangic_ns && k->durum_baslangic_ns > 0) {
                uint64_t kalan_ns = bitis_ns - k->durum_baslangic_ns;
                if (k->durum == DURUM_KILIT_BEKLIYOR) {
                    kilit_ns += kalan_ns;
                } else if (k->durum == DURUM_TAMPON_DOLU_BEKLIYOR) {
                    dolu_ns += kalan_ns;
                } else if (k->durum == DURUM_TAMPON_BOS_BEKLIYOR) {
                    bos_ns += kalan_ns;
                }
            }
        }

        uint64_t toplam_ns = kilit_ns + dolu_ns + bos_ns;
        im->kilit_bloke_ms = ns_to_ms(kilit_ns);
        im->dolu_bloke_ms = ns_to_ms(dolu_ns);
        im->bos_bloke_ms = ns_to_ms(bos_ns);
        im->toplam_bloke_ms = ns_to_ms(toplam_ns);

        if (im->islem_sayisi > 0) {
            im->islem_bekleme_var = true;
            im->ort_islem_bekleme_ms = im->toplam_bloke_ms / (double)im->islem_sayisi;
        }

        genel_islem_sayisi += im->islem_sayisi;
        genel_kilit_ns += kilit_ns;
        genel_dolu_ns += dolu_ns;
        genel_bos_ns += bos_ns;
    }

    if (m->sure_sn > 0.0) {
        m->saf_verim_oge_sn = (double)m->saf_tuketilen / m->sure_sn;
    }

    m->toplam_kilit_bloke_ms = ns_to_ms(genel_kilit_ns);
    m->toplam_dolu_bloke_ms = ns_to_ms(genel_dolu_ns);
    m->toplam_bos_bloke_ms = ns_to_ms(genel_bos_ns);
    m->toplam_bloke_ms = ns_to_ms(genel_kilit_ns + genel_dolu_ns + genel_bos_ns);

    if (genel_islem_sayisi > 0) {
        m->genel_islem_bekleme_var = true;
        m->genel_ort_islem_bekleme_ms = m->toplam_bloke_ms / (double)genel_islem_sayisi;
    }

    /* Kilitlenme metrikleri */
    if (izleyici_hazir && ki != NULL) {
        m->kilitlenme_sayisi = ki->toplam_kilitlenme_sayisi;
        m->dongusel_kilitlenme_sayisi = ki->dongusel_kilitlenme_sayisi;
        m->tampon_kilitlenme_sayisi = ki->tampon_kilitlenme_sayisi;
        m->kurtarma_sayisi = ki->kurtarma_sayisi;
        if (m->sure_sn > 0.0) {
            m->kilitlenme_siklik_dk = ((double)m->kilitlenme_sayisi * 60.0) / m->sure_sn;
        }
    }

    /* CPU kullanımı (getrusage) */
    if (cpu_baslangic != NULL && cpu_bitis != NULL) {
        m->cpu_user_sn = timeval_fark_sn(&cpu_baslangic->ru_utime, &cpu_bitis->ru_utime);
        m->cpu_sys_sn = timeval_fark_sn(&cpu_baslangic->ru_stime, &cpu_bitis->ru_stime);
        m->cpu_toplam_sn = m->cpu_user_sn + m->cpu_sys_sn;
        if (m->sure_sn > 0.0) {
            m->cpu_yuzde = (m->cpu_toplam_sn / m->sure_sn) * 100.0;
        }
    }
}

void metrikleri_yazdir(const PerformansMetrikleri *m) {
    if (m == NULL) {
        return;
    }

    printf("\n=== Performans Metrikleri (CLOCK_MONOTONIC / getrusage) ===\n");
    printf("Ölçüm süresi                        : %.3f sn\n", m->sure_sn);
    printf("Toplam verim (tüm tampon çıkışları) : %.2f öğe/sn (%lu öğe)\n",
           m->toplam_verim_oge_sn, m->toplam_cikarilan);
    printf("Saf tüketici verimi                 : %.2f öğe/sn (%lu öğe)\n",
           m->saf_verim_oge_sn, m->saf_tuketilen);
    printf("Ort. öğenin tamponda kalış süresi   : %.3f ms\n",
           m->genel_ort_tampon_bekleme_ms);
    if (m->genel_islem_bekleme_var) {
        printf("Ort. işlem başı bekleme süresi      : %.3f ms (uyku hariç)\n",
               m->genel_ort_islem_bekleme_ms);
    } else {
        printf("Ort. işlem başı bekleme süresi      : - (tamamlanan işlem yok)\n");
    }
    printf("Toplam bloke süreleri (ms)          : kilit=%.3f | dolu=%.3f | boş=%.3f | toplam=%.3f\n",
           m->toplam_kilit_bloke_ms,
           m->toplam_dolu_bloke_ms,
           m->toplam_bos_bloke_ms,
           m->toplam_bloke_ms);
    printf("Kilitlenme                          : %lu olay (%.2f olay/dk) [döngü=%lu, tampon=%lu, kurtarma=%lu]\n",
           m->kilitlenme_sayisi,
           m->kilitlenme_siklik_dk,
           m->dongusel_kilitlenme_sayisi,
           m->tampon_kilitlenme_sayisi,
           m->kurtarma_sayisi);
    printf("CPU kullanımı (getrusage)           : %.3f sn (user=%.3f, sys=%.3f) | %%%.2f\n",
           m->cpu_toplam_sn,
           m->cpu_user_sn,
           m->cpu_sys_sn,
           m->cpu_yuzde);

    printf("\nTampon Bazlı Metrikler:\n");
    printf("  %-6s | %8s | %10s | %12s | %15s\n",
           "Tampon", "Kapasite", "Tüketilen", "Verim(ö/sn)", "Ort.Kuyruk(ms)");
    printf("  -------+----------+------------+--------------+----------------\n");
    for (size_t i = 0; i < m->tampon_sayisi; i++) {
        const TamponMetrik *tm = &m->tamponlar[i];
        printf("  %-6s | %8d | %10lu | %12.2f | %15.3f\n",
               tm->ad,
               tm->kapasite,
               tm->cikarilan,
               tm->verim_oge_sn,
               tm->ort_tampon_bekleme_ms);
    }

    printf("\nİş Parçacığı Bloke ve Bekleme Süreleri (ms, uyku hariç):\n");
    printf("  %-6s | %-16s | %10s | %10s | %10s | %10s | %12s\n",
           "Kimlik", "Tür", "Kilit", "Dolu", "Boş", "Toplam", "İşlemBaşıOrt");
    printf("  -------+------------------+------------+------------+------------+------------+-------------\n");
    for (size_t i = 0; i < m->is_parcacigi_sayisi; i++) {
        const IsParcacigiMetrik *im = &m->is_parcaciklari[i];
        if (im->islem_bekleme_var) {
            printf("  %-6s | %-16s | %10.3f | %10.3f | %10.3f | %10.3f | %12.3f\n",
                   im->id,
                   is_parcacigi_turu_metni(im->tur),
                   im->kilit_bloke_ms,
                   im->dolu_bloke_ms,
                   im->bos_bloke_ms,
                   im->toplam_bloke_ms,
                   im->ort_islem_bekleme_ms);
        } else {
            printf("  %-6s | %-16s | %10.3f | %10.3f | %10.3f | %10.3f | %12s\n",
                   im->id,
                   is_parcacigi_turu_metni(im->tur),
                   im->kilit_bloke_ms,
                   im->dolu_bloke_ms,
                   im->bos_bloke_ms,
                   im->toplam_bloke_ms,
                   "-");
        }
    }
}

bool metrikleri_csv_yaz(const PerformansMetrikleri *m,
                        const char *dosya_yolu,
                        char *hata_mesaji,
                        size_t hata_boyut) {
    if (m == NULL || dosya_yolu == NULL || dosya_yolu[0] == '\0') {
        return false;
    }

    ust_dizin_olustur_gerekirse(dosya_yolu);

    FILE *dosya = fopen(dosya_yolu, "w");
    if (dosya == NULL) {
        if (hata_mesaji != NULL && hata_boyut > 0) {
            snprintf(hata_mesaji, hata_boyut,
                     "CSV dosyası açılamadı ('%s'): %s",
                     dosya_yolu, strerror(errno));
        }
        return false;
    }

    /* CSV başlık satırı */
    fprintf(dosya,
            "kategori,ad,tur,sure_sn,eklenen,tuketilen,kalan,verim_oge_sn,"
            "ort_tampon_bekleme_ms,ort_islem_bekleme_ms,"
            "kilit_bloke_ms,dolu_bloke_ms,bos_bloke_ms,toplam_bloke_ms,"
            "kilitlenme_sayisi,kilitlenme_siklik_dk,kurtarma_sayisi,"
            "cpu_user_sn,cpu_sys_sn,cpu_toplam_sn,cpu_yuzde\n");

    /* Genel özet satırı */
    fprintf(dosya,
            "GENEL,TOPLAM,sistem,%.3f,%lu,%lu,%lu,%.4f,%.4f,%.4f,"
            "%.4f,%.4f,%.4f,%.4f,%lu,%.4f,%lu,%.4f,%.4f,%.4f,%.2f\n",
            m->sure_sn,
            m->toplam_eklenen,
            m->toplam_cikarilan,
            m->toplam_kalan,
            m->toplam_verim_oge_sn,
            m->genel_ort_tampon_bekleme_ms,
            m->genel_islem_bekleme_var ? m->genel_ort_islem_bekleme_ms : 0.0,
            m->toplam_kilit_bloke_ms,
            m->toplam_dolu_bloke_ms,
            m->toplam_bos_bloke_ms,
            m->toplam_bloke_ms,
            m->kilitlenme_sayisi,
            m->kilitlenme_siklik_dk,
            m->kurtarma_sayisi,
            m->cpu_user_sn,
            m->cpu_sys_sn,
            m->cpu_toplam_sn,
            m->cpu_yuzde);

    /* Tampon bazlı satırlar */
    for (size_t i = 0; i < m->tampon_sayisi; i++) {
        const TamponMetrik *tm = &m->tamponlar[i];
        fprintf(dosya,
                "TAMPON,%s,tampon,%.3f,%lu,%lu,%lu,%.4f,%.4f,0.0000,"
                "0.0000,0.0000,0.0000,0.0000,0,0.0000,0,0.0000,0.0000,0.0000,0.00\n",
                tm->ad,
                m->sure_sn,
                tm->eklenen,
                tm->cikarilan,
                tm->kalan,
                tm->verim_oge_sn,
                tm->ort_tampon_bekleme_ms);
    }

    /* İş parçacığı bazlı satırlar */
    for (size_t i = 0; i < m->is_parcacigi_sayisi; i++) {
        const IsParcacigiMetrik *im = &m->is_parcaciklari[i];
        fprintf(dosya,
                "IS_PARCACIGI,%s,%s,%.3f,%lu,%lu,%lu,0.0000,0.0000,%.4f,"
                "%.4f,%.4f,%.4f,%.4f,0,0.0000,0,0.0000,0.0000,0.0000,0.00\n",
                im->id,
                is_parcacigi_turu_metni(im->tur),
                m->sure_sn,
                im->uretilen,
                im->tuketilen,
                im->elinde_oge,
                im->islem_bekleme_var ? im->ort_islem_bekleme_ms : 0.0,
                im->kilit_bloke_ms,
                im->dolu_bloke_ms,
                im->bos_bloke_ms,
                im->toplam_bloke_ms);
    }

    if (fclose(dosya) != 0) {
        if (hata_mesaji != NULL && hata_boyut > 0) {
            snprintf(hata_mesaji, hata_boyut,
                     "CSV dosyası kapatılırken hata oluştu ('%s'): %s",
                     dosya_yolu, strerror(errno));
        }
        return false;
    }

    return true;
}
