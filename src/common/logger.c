#define _POSIX_C_SOURCE 200809L

#include "common/logger.h"
#include "common/utils.h"

#include <errno.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

/* Olay türünün mevcut ayrıntı seviyesinde yazılıp yazılmayacağını belirler */
static bool tur_etkin_mi(LogSeviyesi seviye, LogTuru tur) {
    if (tur == LOG_TUR_BILGI || tur == LOG_TUR_UYARI ||
        tur == LOG_TUR_HATA || tur == LOG_TUR_DEADLOCK) {
        return true;
    }
    if (tur == LOG_TUR_URET || tur == LOG_TUR_TUKET || tur == LOG_TUR_BEKLE) {
        return seviye >= LOG_SEVIYE_NORMAL;
    }
    /* LOG_TUR_KILIT yalnızca en ayrıntılı seviyede yazılır */
    return seviye >= LOG_SEVIYE_DETAY;
}

static const char *log_turu_etiketi(LogTuru tur) {
    switch (tur) {
        case LOG_TUR_BILGI:    return "BILGI";
        case LOG_TUR_UYARI:    return "UYARI";
        case LOG_TUR_HATA:     return "HATA";
        case LOG_TUR_DEADLOCK: return "DEADLOCK";
        case LOG_TUR_URET:     return "URET";
        case LOG_TUR_TUKET:    return "TUKET";
        case LOG_TUR_BEKLE:    return "BEKLE";
        case LOG_TUR_KILIT:    return "KILIT";
        default:               return "GENEL";
    }
}

/* "logs" klasörünü yoksa oluşturur */
static bool logs_dizini_hazirla(char *hata_mesaji, size_t hata_boyut) {
    if (mkdir("logs", 0755) != 0 && errno != EEXIST) {
        snprintf(hata_mesaji, hata_boyut,
                 "'logs/' dizini oluşturulamadı: %s",
                 strerror(errno));
        return false;
    }
    return true;
}

/* Dosya yolundan üst dizin varsa oluşturmayı dener (ör. logs/deneme.log) */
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

bool log_seviyesi_ayristir(const char *metin, LogSeviyesi *seviye) {
    if (metin == NULL || seviye == NULL) {
        return false;
    }

    if (strcmp(metin, "0") == 0 || strcmp(metin, "sessiz") == 0) {
        *seviye = LOG_SEVIYE_SESSIZ;
        return true;
    }
    if (strcmp(metin, "1") == 0 || strcmp(metin, "normal") == 0) {
        *seviye = LOG_SEVIYE_NORMAL;
        return true;
    }
    if (strcmp(metin, "2") == 0 || strcmp(metin, "detay") == 0) {
        *seviye = LOG_SEVIYE_DETAY;
        return true;
    }
    return false;
}

const char *log_seviyesi_metni(LogSeviyesi seviye) {
    switch (seviye) {
        case LOG_SEVIYE_SESSIZ: return "sessiz (0)";
        case LOG_SEVIYE_NORMAL: return "normal (1)";
        case LOG_SEVIYE_DETAY:  return "detay (2)";
        default:                return "bilinmeyen";
    }
}

bool logger_baslat(Logger *logger,
                   LogSeviyesi seviye,
                   bool ekrana_yaz,
                   const char *dosya_yolu,
                   char *hata_mesaji,
                   size_t hata_boyut) {
    if (logger == NULL || hata_mesaji == NULL || hata_boyut == 0) {
        return false;
    }

    memset(logger, 0, sizeof(*logger));
    logger->seviye = seviye;
    logger->ekrana_yaz = ekrana_yaz;
    hata_mesaji[0] = '\0';

    if (pthread_mutex_init(&logger->kilit, NULL) != 0) {
        snprintf(hata_mesaji, hata_boyut, "Log kilidi (mutex) başlatılamadı.");
        return false;
    }
    logger->kilit_hazir = true;

    /* Kullanıcı dosya loglamasını açıkça kapattıysa çık */
    if (dosya_yolu != NULL && strcmp(dosya_yolu, "yok") == 0) {
        return true;
    }

    if (dosya_yolu == NULL) {
        if (!logs_dizini_hazirla(hata_mesaji, hata_boyut)) {
            logger_kapat(logger);
            return false;
        }

        time_t simdi = time(NULL);
        struct tm yerel;
        localtime_r(&simdi, &yerel);

        char zaman_eki[32];
        strftime(zaman_eki, sizeof(zaman_eki), "%Y%m%d_%H%M%S", &yerel);

        snprintf(logger->dosya_yolu, sizeof(logger->dosya_yolu),
                 "logs/simulasyon_%s.log", zaman_eki);
    } else {
        if (!metin_kopyala(logger->dosya_yolu, sizeof(logger->dosya_yolu), dosya_yolu)) {
            snprintf(hata_mesaji, hata_boyut,
                     "Log dosya yolu çok uzun (en fazla %zu karakter).",
                     sizeof(logger->dosya_yolu) - 1);
            logger_kapat(logger);
            return false;
        }
        ust_dizin_olustur_gerekirse(logger->dosya_yolu);
    }

    logger->dosya = fopen(logger->dosya_yolu, "w");
    if (logger->dosya == NULL) {
        snprintf(hata_mesaji, hata_boyut,
                 "Log dosyası açılamadı ('%s'): %s",
                 logger->dosya_yolu, strerror(errno));
        logger_kapat(logger);
        return false;
    }

    /* Satır tamponlaması: çıktılar satır satır düzenli yazılır */
    setvbuf(logger->dosya, NULL, _IOLBF, 0);
    return true;
}

void logger_kapat(Logger *logger) {
    if (logger == NULL) {
        return;
    }

    if (logger->kilit_hazir) {
        pthread_mutex_lock(&logger->kilit);
        if (logger->dosya != NULL) {
            fflush(logger->dosya);
            fclose(logger->dosya);
            logger->dosya = NULL;
        }
        pthread_mutex_unlock(&logger->kilit);
        pthread_mutex_destroy(&logger->kilit);
        logger->kilit_hazir = false;
    }
}

void logger_yaz(Logger *logger,
                LogTuru tur,
                const char *kimlik,
                const char *bicim,
                ...) {
    if (logger == NULL || !logger->kilit_hazir || bicim == NULL) {
        return;
    }

    if (!tur_etkin_mi(logger->seviye, tur)) {
        return;
    }

    /* Gerçek zamanlı milisaniyeli zaman damgası oluştur */
    struct timespec ts;
    struct tm yerel;
    clock_gettime(CLOCK_REALTIME, &ts);
    localtime_r(&ts.tv_sec, &yerel);
    long ms = ts.tv_nsec / 1000000L;

    char zaman_metni[32];
    snprintf(zaman_metni, sizeof(zaman_metni), "%02d:%02d:%02d.%03ld",
             yerel.tm_hour, yerel.tm_min, yerel.tm_sec, ms);

    char icerik[512];
    va_list args;
    va_start(args, bicim);
    vsnprintf(icerik, sizeof(icerik), bicim, args);
    va_end(args);

    const char *etiket = log_turu_etiketi(tur);
    const char *gorunen_kimlik = (kimlik != NULL && kimlik[0] != '\0') ? kimlik : "SISTEM";

    /* Yaprak kilit: yalnızca çıktı yazımı süresince tutulur */
    pthread_mutex_lock(&logger->kilit);

    if (logger->ekrana_yaz) {
        FILE *akis = (tur == LOG_TUR_HATA || tur == LOG_TUR_UYARI || tur == LOG_TUR_DEADLOCK)
                         ? stderr
                         : stdout;
        fprintf(akis, "[%s] [%-6s] [%-8s] %s\n",
                zaman_metni, gorunen_kimlik, etiket, icerik);
        if (tur == LOG_TUR_DEADLOCK) {
            fflush(akis);
        }
    }

    if (logger->dosya != NULL) {
        fprintf(logger->dosya, "[%s] [%-6s] [%-8s] %s\n",
                zaman_metni, gorunen_kimlik, etiket, icerik);
        if (tur == LOG_TUR_DEADLOCK) {
            fflush(logger->dosya);
        }
    }

    pthread_mutex_unlock(&logger->kilit);
}
