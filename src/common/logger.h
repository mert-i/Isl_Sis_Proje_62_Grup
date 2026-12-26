#ifndef LOGGER_H
#define LOGGER_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* Komut satırından seçilebilen ayrıntı seviyeleri */
typedef enum {
    LOG_SEVIYE_SESSIZ = 0,   /* Yalnızca sistem mesajları, uyarı, hata ve deadlock */
    LOG_SEVIYE_NORMAL = 1,   /* Üretme, tüketme ve tamponda bekleme olayları */
    LOG_SEVIYE_DETAY  = 2    /* Normal + tüm kilit alma/bırakma ve uyanma izi */
} LogSeviyesi;

/* Log kaydının olay türü */
typedef enum {
    LOG_TUR_BILGI = 0,
    LOG_TUR_UYARI,
    LOG_TUR_HATA,
    LOG_TUR_DEADLOCK,
    LOG_TUR_URET,
    LOG_TUR_TUKET,
    LOG_TUR_BEKLE,
    LOG_TUR_KILIT
} LogTuru;

/* İş parçacığı güvenli loglama yöneticisi */
typedef struct {
    pthread_mutex_t kilit;     /* Yaprak kilit: içindeyken başka kilit alınmaz */
    LogSeviyesi seviye;
    bool ekrana_yaz;
    FILE *dosya;
    char dosya_yolu[256];
    bool kilit_hazir;
} Logger;

/*
 * Log yöneticisini başlatır.
 * dosya_yolu NULL ise "logs/simulasyon_YYYYAAGG_SSDDSS.log" otomatik açılır.
 * dosya_yolu "yok" ise dosyaya yazılmaz.
 * "logs" dizini yoksa oluşturulur.
 */
bool logger_baslat(Logger *logger,
                   LogSeviyesi seviye,
                   bool ekrana_yaz,
                   const char *dosya_yolu,
                   char *hata_mesaji,
                   size_t hata_boyut);

/*
 * Açık log dosyasını kapatır ve mutex kaynağını serbest bırakır.
 */
void logger_kapat(Logger *logger);

/*
 * Komut satırından gelen seviye metnini LogSeviyesi değerine çevirir.
 * Desteklenenler: "0"/"sessiz", "1"/"normal", "2"/"detay".
 */
bool log_seviyesi_ayristir(const char *metin, LogSeviyesi *seviye);

/*
 * Seviyeyi okunabilir Türkçe metne çevirir.
 */
const char *log_seviyesi_metni(LogSeviyesi seviye);

/*
 * Biçimlendirilmiş, zaman damgalı ve iş parçacığı güvenli bir log satırı yazar.
 * Olay türü geçerli ayrıntı seviyesinin üzerindeyse hiçbir şey yazılmaz.
 */
void logger_yaz(Logger *logger,
                LogTuru tur,
                const char *kimlik,
                const char *bicim,
                ...);

#endif /* LOGGER_H */
