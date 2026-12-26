#!/usr/bin/env bash
# İşletim Sistemleri Projesi - Tüm deneyleri derleyip sırayla çalıştırır.
# Herhangi bir hata durumunda hemen durur (set -euo pipefail).

set -euo pipefail

# Betiğin bulunduğu proje kök dizinine geç
KOK_DIZIN="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$KOK_DIZIN"

SONUC_DIZINI="results"
OZET_CSV="${SONUC_DIZINI}/ozet.csv"
ORNEK_CIKTI="${SONUC_DIZINI}/ornek_olaylar_cikti.txt"
# Tüm deneyler aynı log seviyesiyle çalıştırılır (varsayılan: 0 / sessiz).
# Gerekirse LOG_SEVIYESI=1 bash deneyleri_calistir.sh şeklinde değiştirilebilir.
LOG_SEVIYESI="${LOG_SEVIYESI:-0}"

# Geçici dosyaları çıkışta temizle
GECICI_ORNEK="$(mktemp /tmp/sim_ornek_XXXXXX.txt)"
GECICI_DENEY3="$(mktemp /tmp/sim_deney3_XXXXXX.txt)"
temizle() {
    rm -f "$GECICI_ORNEK" "$GECICI_DENEY3"
}
trap temizle EXIT

echo "=== 1) Derleme (make clean && make) ==="
make clean && make

mkdir -p "$SONUC_DIZINI"

echo ""
echo "=== 2) Zorunlu olayları gösteren kısa örnek çalıştırmalar ==="
# Örnek yapılandırmadan 1 sn'lik ayrıntılı iz (üretme, tüketme, bekleme, kilit)
sed 's/^t:20/t:1/' configs/ornek.txt > "$GECICI_ORNEK"
# Deney 3'ten 2 sn'lik ayrıntılı iz (kilit + deadlock tespiti)
sed 's/^t:60/t:2/' configs/deney3.txt > "$GECICI_DENEY3"

{
    echo "================================================================"
    echo "BOLUM A: configs/ornek.txt (1 sn, -v 2)"
    echo "Gosterilen olaylar: URET, TUKET, BEKLE, KILIT"
    echo "================================================================"
    ./sim -v 2 -l "${SONUC_DIZINI}/ornek_olaylar.log" "$GECICI_ORNEK" 2>&1
    echo ""
    echo "================================================================"
    echo "BOLUM B: configs/deney3.txt (2 sn, -v 2)"
    echo "Gosterilen olaylar: KILIT, DEADLOCK"
    echo "================================================================"
    ./sim -v 2 -l "${SONUC_DIZINI}/ornek_deadlock.log" "$GECICI_DENEY3" 2>&1
} > "$ORNEK_CIKTI"

echo "Kısa örnek olay çıktısı kaydedildi: ${ORNEK_CIKTI}"

echo ""
echo "=== 3) Tüm deneylerin çalıştırılması (LOG_SEVIYESI=${LOG_SEVIYESI}) ==="
DENEYLER=(
    "deney1"
    "deney2"
    "deney3"
    "deney3_kurtarma"
    "deney4"
    "deney5"
)

rm -f "$OZET_CSV"
BASLIK_YAZILDI=0

for DENEY in "${DENEYLER[@]}"; do
    CFG="configs/${DENEY}.txt"
    CIKTI_DOSYA="${SONUC_DIZINI}/${DENEY}_cikti.txt"
    CSV_DOSYA="${SONUC_DIZINI}/${DENEY}.csv"
    LOG_DOSYA="${SONUC_DIZINI}/${DENEY}.log"

    if [[ ! -f "$CFG" ]]; then
        echo "Hata: Yapılandırma dosyası bulunamadı: ${CFG}" >&2
        exit 1
    fi

    echo "--- Çalıştırılıyor: ${DENEY} (${CFG}) ---"
    ./sim -v "$LOG_SEVIYESI" -l "$LOG_DOSYA" -c "$CSV_DOSYA" "$CFG" > "$CIKTI_DOSYA" 2>&1

    # Özet CSV başlığını ilk deneyden al
    if [[ "$BASLIK_YAZILDI" -eq 0 ]]; then
        BASLIK="$(head -n 1 "$CSV_DOSYA")"
        echo "deney,${BASLIK}" > "$OZET_CSV"
        BASLIK_YAZILDI=1
    fi

    # Her deneyin GENEL satırını karşılaştırmalı ozet.csv dosyasına ekle
    GENEL_SATIR="$(grep '^GENEL,' "$CSV_DOSYA" | head -n 1)"
    if [[ -z "$GENEL_SATIR" ]]; then
        echo "Hata: ${CSV_DOSYA} içinde GENEL satırı bulunamadı." >&2
        exit 1
    fi
    echo "${DENEY},${GENEL_SATIR}" >> "$OZET_CSV"

    echo "Tamamlandı: ${DENEY} -> ${CIKTI_DOSYA}, ${CSV_DOSYA}"
done

echo ""
echo "=== 4) Tüm deneyler tamamlandı ==="
echo "Karşılaştırmalı özet CSV: ${OZET_CSV}"
cat "$OZET_CSV"
