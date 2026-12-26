#!/usr/bin/env bash
# İşletim Sistemleri Projesi - Otomatik Doğrulama ve Test Paketi
# Kullanım: make test  (veya bash tests/test_calistir.sh)

set -euo pipefail

KOK_DIZIN="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$KOK_DIZIN"

GECICI_DIZIN="$(mktemp -d /tmp/sim_test_XXXXXX)"
temizle() {
    rm -rf "$GECICI_DIZIN" build_tsan sim_tsan
}
trap temizle EXIT

TOPLAM=0
BASARILI=0

baslik() {
    echo ""
    echo "=== $1 ==="
}

gecildi() {
    TOPLAM=$((TOPLAM + 1))
    BASARILI=$((BASARILI + 1))
    echo "[GECTI] $1"
}

basarisiz() {
    TOPLAM=$((TOPLAM + 1))
    echo "[KALDI] $1" >&2
    exit 1
}

hatali_komut_bekle() {
    local ad="$1"
    shift
    set +e
    local cikti
    cikti="$("$@" 2>&1)"
    local kod=$?
    set -e
    if [[ "$kod" -eq 0 ]]; then
        echo "$cikti" >&2
        basarisiz "$ad (sıfır dışı çıkış kodu bekleniyordu, 0 döndü)"
    fi
    gecildi "$ad (beklenen hata kodu: $kod)"
}

hatali_yapilandirma_test_et() {
    local ad="$1"
    local icerik="$2"
    local cfg="${GECICI_DIZIN}/bad_${TOPLAM}.txt"
    printf '%s\n' "$icerik" > "$cfg"
    hatali_komut_bekle "$ad" ./sim -l yok "$cfg"
}

if [[ ! -x ./sim ]]; then
    echo "Hata: ./sim çalıştırılabilir dosyası bulunamadı. Önce 'make' çalıştırın." >&2
    exit 1
fi

baslik "1) Komut Satırı ve Hatalı Yapılandırma Testleri"

hatali_komut_bekle "Olmayan yapılandırma dosyası" ./sim -l yok "${GECICI_DIZIN}/yok.txt"
hatali_komut_bekle "Bilinmeyen CLI seçeneği" ./sim --bilinmeyen-secenek
hatali_komut_bekle "Eksik -v parametresi" ./sim -v
hatali_komut_bekle "Geçersiz log seviyesi (-v 9)" ./sim -v 9 configs/ornek.txt

hatali_yapilandirma_test_et "Tampon tanımı eksik" "
t:1
P1>A
A>C1
A>C2
P1:10
C1:10
C2:10
"

hatali_yapilandirma_test_et "Çalışma süresi (t:) eksik" "
A[4]
P1>A
A>C1
A>C2
P1:10
C1:10
C2:10
"

hatali_yapilandirma_test_et "3'ten az iş parçacığı" "
A[4]
t:1
P1>A
A>C1
P1:10
C1:10
"

hatali_yapilandirma_test_et "Tanımsız tampon referansı" "
A[4]
t:1
P1>Z
A>C1
A>C2
P1:10
C1:10
C2:10
"

hatali_yapilandirma_test_et "Sıfır tampon boyutu (A[0])" "
A[0]
t:1
P1>A
A>C1
A>C2
P1:10
C1:10
C2:10
"

hatali_yapilandirma_test_et "Geçersiz zamanlama değeri (P1:0)" "
A[4]
t:1
P1>A
A>C1
A>C2
P1:0
C1:10
C2:10
"

hatali_yapilandirma_test_et "Yinelenen iş parçacığı kimliği" "
A[4]
B[4]
t:1
P1>A
P1>B
A>C1
P1:10
C1:10
"

hatali_yapilandirma_test_et "kilit_testi:1 ile tek tampon" "
A[4]
t:1
kilit_testi:1
P1>A
A>C1
A>C2
P1:10
C1:10
C2:10
"

hatali_yapilandirma_test_et "İki tampon arası doğrudan bağlantı (A>B)" "
A[4]
B[4]
t:1
A>B
P1>A
B>C1
P1:10
C1:10
"

hatali_yapilandirma_test_et "Tanımsız iş parçacığına zamanlama (Z:5)" "
A[4]
t:1
P1>A
A>C1
A>C2
P1:10
C1:10
C2:10
Z:5
"

baslik "2) Tutarlılık ve Detaylı Loglama Testi (-v 2, t:2)"

ORNEK_CFG="${GECICI_DIZIN}/ornek_2sn.txt"
ORNEK_LOG="${GECICI_DIZIN}/ornek_2sn.log"
ORNEK_CIKTI="${GECICI_DIZIN}/ornek_2sn_cikti.txt"
sed 's/^t:20/t:2/' configs/ornek.txt > "$ORNEK_CFG"

./sim -v 2 -l "$ORNEK_LOG" "$ORNEK_CFG" > "$ORNEK_CIKTI" 2>&1 || basarisiz "ornek 2 sn çalıştırması sıfır dışı döndü"

grep -q "Uyarı: 'C3' iş parçacığı için süre belirtilmedi" "$ORNEK_CIKTI" || basarisiz "C3 varsayılan süre uyarısı görülmedi"
grep -q "Sonuç: TUTARLI (kayıp/çift öğe yok)" "$ORNEK_CIKTI" || basarisiz "ornek tutarlılık kontrolü başarısız"
grep -q "\[URET    \]" "$ORNEK_LOG" || basarisiz "ornek logda [URET] satırı eksik"
grep -q "\[TUKET   \]" "$ORNEK_LOG" || basarisiz "ornek logda [TUKET] satırı eksik"
grep -q "kilidini aldı" "$ORNEK_LOG" || basarisiz "ornek logda 'kilidini aldı' satırı eksik"
grep -q "kilidini bıraktı" "$ORNEK_LOG" || basarisiz "ornek logda 'kilidini bıraktı' satırı eksik"
gecildi "Tutarlılık + -v 2 log olayları (URET, TUKET, KILIT)"

baslik "3) Deadlock Testi — Kurtarma Kapalı (kurtarma:0, t:2)"

DL0_CFG="${GECICI_DIZIN}/deney3_kapali_2sn.txt"
DL0_CIKTI="${GECICI_DIZIN}/deney3_kapali_2sn_cikti.txt"
sed 's/^t:60/t:2/' configs/deney3.txt > "$DL0_CFG"

./sim -v 1 -l yok "$DL0_CFG" > "$DL0_CIKTI" 2>&1 || basarisiz "deadlock (kurtarma:0) çalıştırması sıfır dışı döndü"

grep -q "KİLİTLENME TESPİT EDİLDİ" "$DL0_CIKTI" || basarisiz "kurtarma:0 koşusunda deadlock tespit edilemedi"
grep -qE "Döngüsel kilit kilitlenmesi[[:space:]]*:[[:space:]]*[1-9][0-9]*" "$DL0_CIKTI" || basarisiz "kurtarma:0 döngüsel kilitlenme sayısı >= 1 değil"
grep -qE "Otomatik kurtarma \(kurban\) sayısı[[:space:]]*:[[:space:]]*0" "$DL0_CIKTI" || basarisiz "kurtarma:0 koşusunda kurtarma sayısı 0 değil"
grep -q "Sonuç: TUTARLI (kayıp/çift öğe yok)" "$DL0_CIKTI" || basarisiz "kurtarma:0 tutarlılık kontrolü başarısız"
gecildi "Deadlock tespiti (kurtarma:0)"

baslik "4) Deadlock Testi — Kurtarma Açık (kurtarma:1, t:2)"

DL1_CFG="${GECICI_DIZIN}/deney3_acik_2sn.txt"
DL1_CIKTI="${GECICI_DIZIN}/deney3_acik_2sn_cikti.txt"
sed 's/^t:60/t:2/' configs/deney3_kurtarma.txt > "$DL1_CFG"

./sim -v 1 -l yok "$DL1_CFG" > "$DL1_CIKTI" 2>&1 || basarisiz "deadlock (kurtarma:1) çalıştırması sıfır dışı döndü"

grep -q "KİLİTLENME TESPİT EDİLDİ" "$DL1_CIKTI" || basarisiz "kurtarma:1 koşusunda deadlock tespit edilemedi"
grep -qE "Otomatik kurtarma \(kurban\) sayısı[[:space:]]*:[[:space:]]*[1-9][0-9]*" "$DL1_CIKTI" || basarisiz "kurtarma:1 koşusunda kurban kurtarma sayısı > 0 değil"
grep -qE "Toplam üretilen \(P \+ R\)[[:space:]]*:[[:space:]]*[1-9][0-9]*" "$DL1_CIKTI" || basarisiz "kurtarma:1 koşusunda sistem ilerlemedi (üretilen 0)"
grep -q "Sonuç: TUTARLI (kayıp/çift öğe yok)" "$DL1_CIKTI" || basarisiz "kurtarma:1 tutarlılık kontrolü başarısız"
gecildi "Deadlock tespiti ve otomatik kurtarma (kurtarma:1)"

baslik "5) ThreadSanitizer (TSan) Derleme ve Kısa Çalıştırma"

mkdir -p build_tsan/common
TSAN_CFLAGS="-std=c11 -Wall -Wextra -pthread -Isrc -fsanitize=thread -g -O1"
SRCS=(
    src/main.c
    src/producer.c
    src/consumer.c
    src/common/utils.c
    src/common/config.c
    src/common/logger.c
    src/common/sync.c
    src/common/buffer.c
    src/common/deadlock.c
    src/common/metrics.c
)
OBJS=()
for s in "${SRCS[@]}"; do
    obj="build_tsan/${s#src/}"
    obj="${obj%.c}.o"
    gcc $TSAN_CFLAGS -c "$s" -o "$obj"
    OBJS+=("$obj")
done
gcc $TSAN_CFLAGS "${OBJS[@]}" -o sim_tsan -pthread

TSAN_OUT1="${GECICI_DIZIN}/tsan_ornek.txt"
TSAN_OUT2="${GECICI_DIZIN}/tsan_kurtarma.txt"

./sim_tsan -v 2 -l yok "$ORNEK_CFG" > "$TSAN_OUT1" 2>&1 || {
    cat "$TSAN_OUT1" >&2
    basarisiz "TSan ornek çalıştırması başarısız"
}
if grep -qE "WARNING: ThreadSanitizer|FATAL: ThreadSanitizer" "$TSAN_OUT1"; then
    cat "$TSAN_OUT1" >&2
    basarisiz "TSan ornek çalıştırmasında veri yarışı/hata raporlandı"
fi
grep -q "Sonuç: TUTARLI (kayıp/çift öğe yok)" "$TSAN_OUT1" || basarisiz "TSan ornek tutarlılık kontrolü başarısız"

./sim_tsan -v 1 -l yok "$DL1_CFG" > "$TSAN_OUT2" 2>&1 || {
    cat "$TSAN_OUT2" >&2
    basarisiz "TSan kurtarma çalıştırması başarısız"
}
if grep -qE "WARNING: ThreadSanitizer|FATAL: ThreadSanitizer" "$TSAN_OUT2"; then
    cat "$TSAN_OUT2" >&2
    basarisiz "TSan kurtarma çalıştırmasında veri yarışı/hata raporlandı"
fi
grep -q "Sonuç: TUTARLI (kayıp/çift öğe yok)" "$TSAN_OUT2" || basarisiz "TSan kurtarma tutarlılık kontrolü başarısız"
gecildi "ThreadSanitizer (TSan) temiz koşu (ornek + kurtarma)"

echo ""
echo "=== Tüm testler başarıyla geçti (${BASARILI}/${TOPLAM}) ==="
