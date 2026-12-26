#define _POSIX_C_SOURCE 200809L

#include "common/utils.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void yorum_temizle(char *satir) {
    if (satir == NULL) {
        return;
    }

    char *yorum_bas = strstr(satir, "//");
    if (yorum_bas != NULL) {
        *yorum_bas = '\0';
    }
}

char *kenar_bosluk_temizle(char *metin) {
    if (metin == NULL) {
        return NULL;
    }

    /* Baştaki boşlukları atla */
    while (*metin != '\0' && isspace((unsigned char)*metin)) {
        metin++;
    }

    if (*metin == '\0') {
        return metin;
    }

    /* Sondaki boşlukları '\0' ile kapat */
    char *son = metin + strlen(metin) - 1;
    while (son > metin && isspace((unsigned char)*son)) {
        *son = '\0';
        son--;
    }

    return metin;
}

bool pozitif_tamsayi_ayristir(const char *metin, int *sonuc) {
    if (metin == NULL || sonuc == NULL || *metin == '\0') {
        return false;
    }

    /* Yalnızca onluk rakamlardan oluşmasını zorunlu kıl (işaret/boşluk yok) */
    for (const char *p = metin; *p != '\0'; p++) {
        if (!isdigit((unsigned char)*p)) {
            return false;
        }
    }

    errno = 0;
    char *bitis = NULL;
    long deger = strtol(metin, &bitis, 10);

    if (errno == ERANGE || bitis == metin || *bitis != '\0') {
        return false;
    }

    if (deger <= 0 || deger > INT_MAX) {
        return false;
    }

    *sonuc = (int)deger;
    return true;
}

bool gecerli_kimlik_mi(const char *metin) {
    if (metin == NULL || *metin == '\0') {
        return false;
    }

    /* İlk karakter harf veya alt çizgi olmalı */
    if (!isalpha((unsigned char)metin[0]) && metin[0] != '_') {
        return false;
    }

    for (const char *p = metin + 1; *p != '\0'; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_') {
            return false;
        }
    }

    return true;
}

bool metin_kopyala(char *hedef, size_t hedef_boyut, const char *kaynak) {
    if (hedef == NULL || kaynak == NULL || hedef_boyut == 0) {
        return false;
    }

    size_t uzunluk = strlen(kaynak);
    if (uzunluk >= hedef_boyut) {
        hedef[0] = '\0';
        return false;
    }

    memcpy(hedef, kaynak, uzunluk + 1);
    return true;
}

void sleep_ms(int ms) {
    if (ms <= 0) {
        return;
    }

    struct timespec istek;
    struct timespec kalan;

    istek.tv_sec = ms / 1000;
    istek.tv_nsec = (long)(ms % 1000) * 1000000L;

    /* EINTR kesintisinde kalan süreyi tamamla */
    while (nanosleep(&istek, &kalan) == -1 && errno == EINTR) {
        istek = kalan;
    }
}

void uyku_bekle_kontrol(int ms, atomic_bool *kapanis_istendi) {
    const int dilim_ms = 50;
    int kalan_ms = ms;

    while (kalan_ms > 0) {
        if (kapanis_istendi != NULL && atomic_load(kapanis_istendi)) {
            return;
        }
        int adim = (kalan_ms > dilim_ms) ? dilim_ms : kalan_ms;
        sleep_ms(adim);
        kalan_ms -= adim;
    }
}

long monotonik_simdi_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (long)ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

uint64_t monotonik_simdi_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

uint32_t rastgele_sonraki(uint32_t *durum) {
    uint32_t x = (durum != NULL && *durum != 0) ? *durum : 0x9E3779B9U;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    if (durum != NULL) {
        *durum = x;
    }
    return x;
}

int geri_cekilme_hesapla_ms(uint32_t *rng_durum, int ardisik_kurban) {
    int adim = (ardisik_kurban > 0) ? (ardisik_kurban - 1) : 0;
    if (adim > 4) {
        /* Üst sınırı 80 ms tabanda tut (maks ~120 ms) */
        adim = 4;
    }

    int taban_ms = 5 << adim; /* 5, 10, 20, 40, 80 ms */
    uint32_t r = rastgele_sonraki(rng_durum);
    int jitter_ms = (int)(r % (uint32_t)(taban_ms + 1));
    int sure_ms = (taban_ms / 2) + jitter_ms;

    return (sure_ms < 2) ? 2 : sure_ms;
}
