#ifndef UTILS_H
#define UTILS_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Satır içindeki "//" yorum işaretinden itibaren olan kısmı keser.
 * Yorum işareti bulunmazsa metin değiştirilmez.
 */
void yorum_temizle(char *satir);

/*
 * Metnin başındaki ve sonundaki boşluk karakterlerini (boşluk, sekme, \r, \n)
 * yerinde temizler. Temizlenmiş metnin başlangıç adresini döndürür.
 */
char *kenar_bosluk_temizle(char *metin);

/*
 * Verilen metnin geçerli bir pozitif tamsayı (> 0) olup olmadığını kontrol eder.
 * Geçerliyse sonucu *sonuc adresine yazar ve true döndürür.
 */
bool pozitif_tamsayi_ayristir(const char *metin, int *sonuc);

/*
 * Verilen metnin geçerli bir tanımlayıcı (tampon veya iş parçacığı adı) olup
 * olmadığını kontrol eder. Harf veya '_' ile başlamalı; harf, rakam veya '_'
 * karakterlerinden oluşmalıdır.
 */
bool gecerli_kimlik_mi(const char *metin);

/*
 * Kaynak metni hedef tampona güvenli biçimde kopyalar ve her zaman '\0' ile
 * sonlandırır. Hedef boyut yeterli değilse false döndürür.
 */
bool metin_kopyala(char *hedef, size_t hedef_boyut, const char *kaynak);

/*
 * Belirtilen milisaniye kadar nanosleep() ile uyur.
 * Sinyal kesintisi (EINTR) durumunda kalan süreyi tamamlamaya devam eder.
 */
void sleep_ms(int ms);

/*
 * Belirtilen milisaniye kadar uyurken kapanış bayrağını düzenli aralıklarla
 * (en fazla 50 ms'lik dilimlerle) kontrol eder. Kapanış istenirse erken döner.
 * İş parçacığı uyurken hiçbir kilit tutulmamalıdır.
 */
void uyku_bekle_kontrol(int ms, atomic_bool *kapanis_istendi);

/*
 * Süre ölçümü için monotonik saat üzerinden milisaniye cinsinden zaman döndürür.
 */
long monotonik_simdi_ms(void);

/*
 * Yüksek hassasiyetli performans ölçümleri için CLOCK_MONOTONIC üzerinden
 * nanosaniye cinsinden zaman damgası döndürür.
 */
uint64_t monotonik_simdi_ns(void);

/*
 * İş parçacığı güvenli, durum tabanlı basit sözde rastgele sayı üreteci (xorshift32).
 */
uint32_t rastgele_sonraki(uint32_t *durum);

/*
 * Kurban seçilen iş parçacığı için sınırlı üstel + rastgele (jitter) geri
 * çekilme süresini milisaniye cinsinden hesaplar.
 */
int geri_cekilme_hesapla_ms(uint32_t *rng_durum, int ardisik_kurban);

#endif /* UTILS_H */
