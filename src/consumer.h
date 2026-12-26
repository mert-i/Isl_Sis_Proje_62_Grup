#ifndef CONSUMER_H
#define CONSUMER_H

/*
 * Saf tüketici iş parçacığı ana döngüsü.
 * arg parametresi IsParcacigiGorevi * türündedir.
 */
void *tuketici_calistir(void *arg);

/*
 * Tüketici-üretici (ara dönüştürücü) iş parçacığı ana döngüsü.
 * Bir tampondan veri alır, işleme süresini kilitsiz uyuyarak simüle eder
 * ve veriyi diğer tampona ekler.
 * arg parametresi IsParcacigiGorevi * türündedir.
 */
void *tuketici_uretici_calistir(void *arg);

#endif /* CONSUMER_H */
