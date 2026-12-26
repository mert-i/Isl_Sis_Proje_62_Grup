#include "common/config.h"
#include "common/utils.h"

#include <stdio.h>
#include <string.h>

/* Dosyada geçen zamanlama satırlarını bağlantı sonrası eşleştirmek için kayıt */
typedef struct {
    char id[MAKS_ISIM_UZUNLUGU];
    int aralik_ms;
    int satir_no;
} ZamanlamaKaydi;

/* Verilen tampon adını yapılandırmada arar; yoksa -1 döndürür */
static int tampon_bul(const Yapilandirma *yap, const char *ad) {
    for (size_t i = 0; i < yap->tampon_sayisi; i++) {
        if (strcmp(yap->tamponlar[i].ad, ad) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* Verilen iş parçacığı kimliğini yapılandırmada arar; yoksa -1 döndürür */
static int is_parcacigi_bul(const Yapilandirma *yap, const char *id) {
    for (size_t i = 0; i < yap->is_parcacigi_sayisi; i++) {
        if (strcmp(yap->is_parcaciklari[i].id, id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* Tampon tanımı satırını ayrıştırır: ör. A[22] */
static bool tampon_satiri_ayristir(char *satir,
                                   int satir_no,
                                   Yapilandirma *yap,
                                   char *hata_mesaji,
                                   size_t hata_boyut) {
    char *ac = strchr(satir, '[');
    char *kapa = strchr(satir, ']');

    if (ac == NULL || kapa == NULL || kapa < ac) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Geçersiz tampon tanımı biçimi ('%s'). Beklenen: AD[BOYUT].",
                 satir_no, satir);
        return false;
    }

    /* Birden fazla köşeli parantez veya kapanıştan sonra ek karakter kontrolü */
    if (strchr(ac + 1, '[') != NULL || strchr(kapa + 1, ']') != NULL) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Tampon tanımında birden fazla parantez var ('%s').",
                 satir_no, satir);
        return false;
    }

    char *artik = kenar_bosluk_temizle(kapa + 1);
    if (*artik != '\0') {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Tampon boyutundan sonra beklenmeyen ifade ('%s').",
                 satir_no, artik);
        return false;
    }

    *ac = '\0';
    *kapa = '\0';

    char *ad = kenar_bosluk_temizle(satir);
    char *boyut_metin = kenar_bosluk_temizle(ac + 1);

    if (!gecerli_kimlik_mi(ad)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Geçersiz tampon adı '%s'.",
                 satir_no, ad);
        return false;
    }

    if (strcmp(ad, "t") == 0 ||
        strcmp(ad, "kilit_testi") == 0 ||
        strcmp(ad, "kurtarma") == 0) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: '%s' adı yapılandırma anahtarı için ayrılmıştır, tampon adı olamaz.",
                 satir_no, ad);
        return false;
    }

    int boyut = 0;
    if (!pozitif_tamsayi_ayristir(boyut_metin, &boyut)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Tampon '%s' için geçersiz boyut '%s' (pozitif tamsayı olmalı).",
                 satir_no, ad, boyut_metin);
        return false;
    }

    if (tampon_bul(yap, ad) >= 0) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Tampon '%s' daha önce tanımlanmış.",
                 satir_no, ad);
        return false;
    }

    if (yap->tampon_sayisi >= MAKS_TAMPON) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: En fazla %d tampon tanımlanabilir.",
                 satir_no, MAKS_TAMPON);
        return false;
    }

    TamponBilgisi *tampon = &yap->tamponlar[yap->tampon_sayisi];
    if (!metin_kopyala(tampon->ad, sizeof(tampon->ad), ad)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Tampon adı '%s' çok uzun (en fazla %d karakter).",
                 satir_no, ad, MAKS_ISIM_UZUNLUGU - 1);
        return false;
    }

    tampon->boyut = boyut;
    yap->tampon_sayisi++;
    return true;
}

/* Yeni iş parçacığı ekler; tekrarlı/çakışan kimlikte hata verir */
static bool is_parcacigi_ekle(Yapilandirma *yap,
                              const char *id,
                              IsParcacigiTuru tur,
                              const char *girdi,
                              const char *cikti,
                              int satir_no,
                              char *hata_mesaji,
                              size_t hata_boyut) {
    if (!gecerli_kimlik_mi(id)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Geçersiz iş parçacığı kimliği '%s'.",
                 satir_no, id);
        return false;
    }

    if (strcmp(id, "t") == 0 ||
        strcmp(id, "kilit_testi") == 0 ||
        strcmp(id, "kurtarma") == 0) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: '%s' adı yapılandırma anahtarı için ayrılmıştır, iş parçacığı kimliği olamaz.",
                 satir_no, id);
        return false;
    }

    if (tampon_bul(yap, id) >= 0) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: '%s' adı bir tamponla çakışıyor.",
                 satir_no, id);
        return false;
    }

    if (is_parcacigi_bul(yap, id) >= 0) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: İş parçacığı '%s' daha önce tanımlanmış.",
                 satir_no, id);
        return false;
    }

    if (yap->is_parcacigi_sayisi >= MAKS_IS_PARCACIGI) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: En fazla %d iş parçacığı tanımlanabilir.",
                 satir_no, MAKS_IS_PARCACIGI);
        return false;
    }

    IsParcacigiBilgisi *ip = &yap->is_parcaciklari[yap->is_parcacigi_sayisi];
    memset(ip, 0, sizeof(*ip));

    if (!metin_kopyala(ip->id, sizeof(ip->id), id)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: İş parçacığı kimliği '%s' çok uzun (en fazla %d karakter).",
                 satir_no, id, MAKS_ISIM_UZUNLUGU - 1);
        return false;
    }

    if (girdi != NULL && !metin_kopyala(ip->girdi_tampon, sizeof(ip->girdi_tampon), girdi)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Girdi tamponu adı '%s' çok uzun.",
                 satir_no, girdi);
        return false;
    }

    if (cikti != NULL && !metin_kopyala(ip->cikti_tampon, sizeof(ip->cikti_tampon), cikti)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Çıktı tamponu adı '%s' çok uzun.",
                 satir_no, cikti);
        return false;
    }

    ip->tur = tur;
    ip->aralik_ms = VARSAYILAN_ARALIK_MS;
    ip->aralik_verildi = false;
    ip->varsayilan_aralik = false;

    yap->is_parcacigi_sayisi++;
    return true;
}

/* Bağlantı satırını ayrıştırır: P1>A, A>C1 veya B>C3>A */
static bool baglanti_satiri_ayristir(char *satir,
                                     int satir_no,
                                     Yapilandirma *yap,
                                     char *hata_mesaji,
                                     size_t hata_boyut) {
    char *parcalar[4];
    int parca_sayisi = 0;

    char *imlec = satir;
    while (true) {
        if (parca_sayisi >= 4) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Bağlantı ifadesinde çok fazla '>' ayracı var.",
                     satir_no);
            return false;
        }

        char *ayrac = strchr(imlec, '>');
        if (ayrac != NULL) {
            *ayrac = '\0';
        }

        parcalar[parca_sayisi] = kenar_bosluk_temizle(imlec);
        if (parcalar[parca_sayisi][0] == '\0') {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Bağlantı ifadesinde boş öğe var.",
                     satir_no);
            return false;
        }

        parca_sayisi++;

        if (ayrac == NULL) {
            break;
        }
        imlec = ayrac + 1;
    }

    if (parca_sayisi == 2) {
        const char *sol = parcalar[0];
        const char *sag = parcalar[1];
        bool sol_tampon = (tampon_bul(yap, sol) >= 0);
        bool sag_tampon = (tampon_bul(yap, sag) >= 0);

        if (sol_tampon && sag_tampon) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: İki tampon arasında ('%s>%s') bir iş parçacığı belirtilmelidir.",
                     satir_no, sol, sag);
            return false;
        }

        if (!sol_tampon && !sag_tampon) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Bağlantıda tanımlanmış tampon bulunamadı ('%s>%s'). "
                     "Tampon boyutlarını bağlantı satırlarından önce tanımlayın.",
                     satir_no, sol, sag);
            return false;
        }

        if (sol_tampon) {
            /* A>C1: tüketici */
            return is_parcacigi_ekle(yap, sag, TUR_TUKETICI, sol, NULL,
                                     satir_no, hata_mesaji, hata_boyut);
        }

        /* P1>A: üretici */
        return is_parcacigi_ekle(yap, sol, TUR_URETICI, NULL, sag,
                                 satir_no, hata_mesaji, hata_boyut);
    }

    if (parca_sayisi == 3) {
        /* B>C3>A: tüketici-üretici (ara dönüştürücü) */
        const char *girdi = parcalar[0];
        const char *id = parcalar[1];
        const char *cikti = parcalar[2];

        if (tampon_bul(yap, girdi) < 0) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Tanımlanmamış girdi tamponu '%s'.",
                     satir_no, girdi);
            return false;
        }

        if (tampon_bul(yap, cikti) < 0) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Tanımlanmamış çıktı tamponu '%s'.",
                     satir_no, cikti);
            return false;
        }

        return is_parcacigi_ekle(yap, id, TUR_TUKETICI_URETICI, girdi, cikti,
                                 satir_no, hata_mesaji, hata_boyut);
    }

    snprintf(hata_mesaji, hata_boyut,
             "Satır %d: Geçersiz bağlantı biçimi. Beklenen: P>TAMPON, TAMPON>C veya TAMPON1>C>TAMPON2.",
             satir_no);
    return false;
}

/* İki nokta içeren satırları ayrıştırır: t:20 veya P1:2 / C1:2 */
static bool iki_nokta_satiri_ayristir(char *satir,
                                      int satir_no,
                                      Yapilandirma *yap,
                                      ZamanlamaKaydi *zamanlamalar,
                                      size_t *zamanlama_sayisi,
                                      char *hata_mesaji,
                                      size_t hata_boyut) {
    char *ayrac = strchr(satir, ':');
    if (ayrac == NULL) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: ':' ayracı bulunamadı.",
                 satir_no);
        return false;
    }

    if (strchr(ayrac + 1, ':') != NULL) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Birden fazla ':' ayracı kullanılamaz.",
                 satir_no);
        return false;
    }

    *ayrac = '\0';
    char *sol = kenar_bosluk_temizle(satir);
    char *sag = kenar_bosluk_temizle(ayrac + 1);

    /* İsteğe bağlı kilit testi anahtarı: kilit_testi:0 veya kilit_testi:1 */
    if (strcmp(sol, "kilit_testi") == 0) {
        if (yap->kilit_testi_verildi) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: 'kilit_testi:' birden fazla kez tanımlanmış.",
                     satir_no);
            return false;
        }
        if (strcmp(sag, "0") == 0) {
            yap->kilit_testi_etkin = false;
        } else if (strcmp(sag, "1") == 0) {
            yap->kilit_testi_etkin = true;
        } else {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: 'kilit_testi' için geçersiz değer '%s' (0 veya 1 olmalı).",
                     satir_no, sag);
            return false;
        }
        yap->kilit_testi_verildi = true;
        return true;
    }

    /* İsteğe bağlı kurtarma anahtarı: kurtarma:0 veya kurtarma:1 */
    if (strcmp(sol, "kurtarma") == 0) {
        if (yap->kurtarma_verildi) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: 'kurtarma:' birden fazla kez tanımlanmış.",
                     satir_no);
            return false;
        }
        if (strcmp(sag, "0") == 0) {
            yap->kurtarma_etkin = false;
        } else if (strcmp(sag, "1") == 0) {
            yap->kurtarma_etkin = true;
        } else {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: 'kurtarma' için geçersiz değer '%s' (0 veya 1 olmalı).",
                     satir_no, sag);
            return false;
        }
        yap->kurtarma_verildi = true;
        return true;
    }

    int deger = 0;
    if (!pozitif_tamsayi_ayristir(sag, &deger)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: '%s' için geçersiz süre değeri '%s' (pozitif tamsayı olmalı).",
                 satir_no, sol, sag);
        return false;
    }

    /* Çalışma süresi satırı: t:<saniye> */
    if (strcmp(sol, "t") == 0) {
        if (yap->sure_verildi) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Çalışma süresi ('t:') birden fazla kez tanımlanmış.",
                     satir_no);
            return false;
        }
        yap->calisma_suresi_sn = deger;
        yap->sure_verildi = true;
        return true;
    }

    /* İş parçacığı zamanlama satırı: ID:<ms> */
    if (!gecerli_kimlik_mi(sol)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: Geçersiz iş parçacığı kimliği '%s'.",
                 satir_no, sol);
        return false;
    }

    if (*zamanlama_sayisi >= MAKS_IS_PARCACIGI) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: En fazla %d zamanlama satırı tanımlanabilir.",
                 satir_no, MAKS_IS_PARCACIGI);
        return false;
    }

    ZamanlamaKaydi *kayit = &zamanlamalar[*zamanlama_sayisi];
    if (!metin_kopyala(kayit->id, sizeof(kayit->id), sol)) {
        snprintf(hata_mesaji, hata_boyut,
                 "Satır %d: İş parçacığı kimliği '%s' çok uzun (en fazla %d karakter).",
                 satir_no, sol, MAKS_ISIM_UZUNLUGU - 1);
        return false;
    }

    kayit->aralik_ms = deger;
    kayit->satir_no = satir_no;
    (*zamanlama_sayisi)++;
    return true;
}

void yapilandirma_baslat(Yapilandirma *yap) {
    if (yap == NULL) {
        return;
    }
    memset(yap, 0, sizeof(*yap));
}

bool yapilandirma_yukle(const char *dosya_yolu,
                        Yapilandirma *yap,
                        char *hata_mesaji,
                        size_t hata_boyut) {
    if (dosya_yolu == NULL || yap == NULL || hata_mesaji == NULL || hata_boyut == 0) {
        return false;
    }

    hata_mesaji[0] = '\0';
    yapilandirma_baslat(yap);

    FILE *dosya = fopen(dosya_yolu, "r");
    if (dosya == NULL) {
        snprintf(hata_mesaji, hata_boyut,
                 "Yapılandırma dosyası açılamadı: '%s'.",
                 dosya_yolu);
        return false;
    }

    ZamanlamaKaydi zamanlamalar[MAKS_IS_PARCACIGI];
    size_t zamanlama_sayisi = 0;

    char satir_tampon[MAKS_SATIR_UZUNLUGU];
    int satir_no = 0;

    while (fgets(satir_tampon, (int)sizeof(satir_tampon), dosya) != NULL) {
        satir_no++;

        /* Satır sonu karakteri yoksa ve dosya bitmediyse satır tampona sığmamıştır */
        size_t uz = strlen(satir_tampon);
        if (uz == sizeof(satir_tampon) - 1 && satir_tampon[uz - 1] != '\n' && !feof(dosya)) {
            fclose(dosya);
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Satır çok uzun (en fazla %d karakter).",
                     satir_no, MAKS_SATIR_UZUNLUGU - 2);
            return false;
        }

        yorum_temizle(satir_tampon);
        char *temiz = kenar_bosluk_temizle(satir_tampon);

        if (*temiz == '\0') {
            continue;
        }

        bool basarili = false;
        if (strchr(temiz, '>') != NULL) {
            /* Aynı satırda hem '>' hem başka sözdizimi olmasın */
            if (strchr(temiz, '[') != NULL || strchr(temiz, ']') != NULL || strchr(temiz, ':') != NULL) {
                snprintf(hata_mesaji, hata_boyut,
                         "Satır %d: Karışık veya geçersiz bağlantı satırı biçimi.",
                         satir_no);
                fclose(dosya);
                return false;
            }
            basarili = baglanti_satiri_ayristir(temiz, satir_no, yap, hata_mesaji, hata_boyut);
        } else if (strchr(temiz, '[') != NULL || strchr(temiz, ']') != NULL) {
            if (strchr(temiz, ':') != NULL) {
                snprintf(hata_mesaji, hata_boyut,
                         "Satır %d: Karışık veya geçersiz tampon tanımı biçimi.",
                         satir_no);
                fclose(dosya);
                return false;
            }
            basarili = tampon_satiri_ayristir(temiz, satir_no, yap, hata_mesaji, hata_boyut);
        } else if (strchr(temiz, ':') != NULL) {
            basarili = iki_nokta_satiri_ayristir(temiz, satir_no, yap,
                                                 zamanlamalar, &zamanlama_sayisi,
                                                 hata_mesaji, hata_boyut);
        } else {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Tanınmayan yapılandırma satırı '%s'.",
                     satir_no, temiz);
            fclose(dosya);
            return false;
        }

        if (!basarili) {
            fclose(dosya);
            return false;
        }
    }

    if (ferror(dosya)) {
        fclose(dosya);
        snprintf(hata_mesaji, hata_boyut,
                 "Dosya okunurken girdi/çıktı hatası oluştu: '%s'.",
                 dosya_yolu);
        return false;
    }

    fclose(dosya);

    /* Genel doğrulamalar */
    if (yap->tampon_sayisi == 0) {
        snprintf(hata_mesaji, hata_boyut,
                 "Yapılandırmada en az bir tampon tanımı (ör. A[22]) bulunmalıdır.");
        return false;
    }

    if (!yap->sure_verildi) {
        snprintf(hata_mesaji, hata_boyut,
                 "Yapılandırmada çalışma süresi (ör. t:20) tanımlanmalıdır.");
        return false;
    }

    if (yap->is_parcacigi_sayisi < MIN_IS_PARCACIGI) {
        snprintf(hata_mesaji, hata_boyut,
                 "Yapılandırmada en az %d iş parçacığı bulunmalıdır (bulunan: %zu).",
                 MIN_IS_PARCACIGI, yap->is_parcacigi_sayisi);
        return false;
    }

    if (yap->kilit_testi_etkin && yap->tampon_sayisi < 2) {
        snprintf(hata_mesaji, hata_boyut,
                 "'kilit_testi:1' için en az 2 tampon (ör. A ve B) tanımlanmalıdır.");
        return false;
    }

    /* Zamanlama kayıtlarını ilgili iş parçacıklarına uygula */
    for (size_t i = 0; i < zamanlama_sayisi; i++) {
        const ZamanlamaKaydi *kayit = &zamanlamalar[i];
        int indeks = is_parcacigi_bul(yap, kayit->id);

        if (indeks < 0) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: Zamanlaması verilen iş parçacığı '%s' bağlantılarda tanımlanmamış.",
                     kayit->satir_no, kayit->id);
            return false;
        }

        IsParcacigiBilgisi *ip = &yap->is_parcaciklari[indeks];
        if (ip->aralik_verildi) {
            snprintf(hata_mesaji, hata_boyut,
                     "Satır %d: İş parçacığı '%s' için zamanlama birden fazla kez tanımlanmış.",
                     kayit->satir_no, kayit->id);
            return false;
        }

        ip->aralik_ms = kayit->aralik_ms;
        ip->aralik_verildi = true;
    }

    /* Aralığı verilmeyen iş parçacıkları için varsayılan değer ata ve uyar */
    for (size_t i = 0; i < yap->is_parcacigi_sayisi; i++) {
        IsParcacigiBilgisi *ip = &yap->is_parcaciklari[i];
        if (!ip->aralik_verildi) {
            ip->aralik_ms = VARSAYILAN_ARALIK_MS;
            ip->varsayilan_aralik = true;
            fprintf(stderr,
                    "Uyarı: '%s' iş parçacığı için süre belirtilmedi; varsayılan %d ms kullanılacak.\n",
                    ip->id, VARSAYILAN_ARALIK_MS);
        }
    }

    return true;
}

const char *is_parcacigi_turu_metni(IsParcacigiTuru tur) {
    switch (tur) {
        case TUR_URETICI:
            return "Üretici";
        case TUR_TUKETICI:
            return "Tüketici";
        case TUR_TUKETICI_URETICI:
            return "Tüketici-Üretici";
        default:
            return "Bilinmeyen";
    }
}

void yapilandirma_yazdir(const Yapilandirma *yap) {
    if (yap == NULL) {
        return;
    }

    size_t uretici_sayisi = 0;
    size_t tuketici_sayisi = 0;
    size_t ara_sayisi = 0;

    printf("=== Yapılandırma Özeti ===\n");
    printf("Çalışma süresi: %d saniye\n", yap->calisma_suresi_sn);
    if (yap->kilit_testi_verildi || yap->kilit_testi_etkin) {
        printf("Kilit testi (zıt sıra): %s\n", yap->kilit_testi_etkin ? "etkin" : "kapalı");
    }
    if (yap->kurtarma_verildi || yap->kurtarma_etkin) {
        printf("Otomatik kurtarma: %s\n", yap->kurtarma_etkin ? "etkin" : "kapalı");
    }
    printf("\n");

    printf("Tamponlar (%zu):\n", yap->tampon_sayisi);
    for (size_t i = 0; i < yap->tampon_sayisi; i++) {
        printf("  - %s [boyut: %d]\n",
               yap->tamponlar[i].ad,
               yap->tamponlar[i].boyut);
    }

    printf("\nİş Parçacıkları (%zu):\n", yap->is_parcacigi_sayisi);
    for (size_t i = 0; i < yap->is_parcacigi_sayisi; i++) {
        const IsParcacigiBilgisi *ip = &yap->is_parcaciklari[i];

        if (ip->tur == TUR_URETICI) {
            uretici_sayisi++;
            printf("  - %-6s | %-16s | -> %s | aralık: %d ms%s\n",
                   ip->id,
                   is_parcacigi_turu_metni(ip->tur),
                   ip->cikti_tampon,
                   ip->aralik_ms,
                   ip->varsayilan_aralik ? " (varsayılan)" : "");
        } else if (ip->tur == TUR_TUKETICI) {
            tuketici_sayisi++;
            printf("  - %-6s | %-16s | %s -> | aralık: %d ms%s\n",
                   ip->id,
                   is_parcacigi_turu_metni(ip->tur),
                   ip->girdi_tampon,
                   ip->aralik_ms,
                   ip->varsayilan_aralik ? " (varsayılan)" : "");
        } else {
            ara_sayisi++;
            printf("  - %-6s | %-16s | %s -> %s | aralık: %d ms%s\n",
                   ip->id,
                   is_parcacigi_turu_metni(ip->tur),
                   ip->girdi_tampon,
                   ip->cikti_tampon,
                   ip->aralik_ms,
                   ip->varsayilan_aralik ? " (varsayılan)" : "");
        }
    }

    printf("\nDağılım: %zu üretici, %zu tüketici, %zu tüketici-üretici\n",
           uretici_sayisi, tuketici_sayisi, ara_sayisi);
}
