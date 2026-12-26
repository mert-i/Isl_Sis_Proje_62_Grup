#ifndef TASK_H
#define TASK_H

#include "common/buffer.h"
#include "common/config.h"
#include "common/logger.h"
#include "common/sync.h"

#include <stdatomic.h>
#include <stdbool.h>

/*
 * Üretici, tüketici ve tüketici-üretici iş parçacıklarına aktarılan
 * ortak görev ve sayaç yapısı.
 */
typedef struct {
    int ip_indeks;                       /* İzleme tablosundaki indeks */
    const IsParcacigiBilgisi *bilgi;     /* Yapılandırma tanımı */
    SinirliTampon *girdi;                /* Tüketim yapılan tampon (üreticide NULL) */
    SinirliTampon *cikti;                /* Üretim yapılan tampon (tüketicide NULL) */
    IzlemeYoneticisi *izleme;            /* Merkezi durum ve kilit izleyici */
    Logger *logger;                      /* İş parçacığı güvenli loglayıcı */
    atomic_bool *kapanis_istendi;        /* Ortak temiz kapanış bayrağı */
    atomic_int *veri_sayaci;             /* Üretilen benzersiz tamsayı sayacı */

    /* Deney 3 (kilit_testi:1) için zıt sıralı kesilebilir kaynak kilitleri */
    bool kilit_testi_etkin;
    KaynakKilidi *ilk_kilit;
    KaynakKilidi *ikinci_kilit;

    /* İş parçacığı sona erdikten sonra ana iş parçacığı tarafından okunur */
    unsigned long uretilen;              /* Tampona başarıyla eklenen öğe */
    unsigned long tuketilen;             /* Tampondan başarıyla alınan öğe */
    unsigned long elinde_oge;            /* Tüketici-üretici kapanırken elde kalan (0/1) */
} IsParcacigiGorevi;

#endif /* TASK_H */
