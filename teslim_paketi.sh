#!/usr/bin/env bash
# İşletim Sistemleri Projesi - Teslim .zip arşivi hazırlama betiği
# Kullanım: bash teslim_paketi.sh [ogrenci_no]
# Varsayılan öğrenci no: B231210022

set -euo pipefail

KOK_DIZIN="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$KOK_DIZIN"

OGRENCI_NO="${1:-B231210022}"
RAPOR_YOLU="docs/REPORT.pdf"
CIKTI_ZIP="${OGRENCI_NO}_teslim.zip"

if [[ -z "$OGRENCI_NO" || "$OGRENCI_NO" == *"/"* || "$OGRENCI_NO" == *".."* ]]; then
    echo "Hata: Geçersiz öğrenci numarası/klasör adı: '${OGRENCI_NO}'" >&2
    exit 1
fi

# Zorunlu dosyaların doğrulaması
if [[ ! -f "$RAPOR_YOLU" ]]; then
    echo "Hata: Teknik rapor bulunamadı: '${RAPOR_YOLU}'." >&2
    echo "Teslim arşivi oluşturulabilmesi için PDF raporu docs/REPORT.pdf konumunda olmalıdır." >&2
    exit 1
fi

for ZORUNLU in "Makefile" "README.md"; do
    if [[ ! -f "$ZORUNLU" ]]; then
        echo "Hata: Zorunlu dosya bulunamadı: '${ZORUNLU}'" >&2
        exit 1
    fi
done

if [[ ! -d "src" ]] || ! find src -type f \( -name '*.c' -o -name '*.h' \) | grep -q .; then
    echo "Hata: src/ altında .c veya .h kaynak dosyası bulunamadı." >&2
    exit 1
fi

if [[ ! -d "configs" ]] || ! find configs -maxdepth 1 -type f -name '*.txt' | grep -q .; then
    echo "Hata: configs/ altında yapılandırma dosyası bulunamadı." >&2
    exit 1
fi

if [[ ! -d "results" ]] || ! find results -maxdepth 1 -type f -name '*_cikti.txt' | grep -q .; then
    echo "Hata: results/ altında terminal çıktısı (*_cikti.txt) bulunamadı. Önce 'make deneyler' çalıştırın." >&2
    exit 1
fi

GECICI_DIZIN="$(mktemp -d /tmp/sim_teslim_XXXXXX)"
temizle() {
    rm -rf "$GECICI_DIZIN"
}
trap temizle EXIT

HEDEF="${GECICI_DIZIN}/${OGRENCI_NO}"
mkdir -p "${HEDEF}/src/common" "${HEDEF}/docs" "${HEDEF}/configs" "${HEDEF}/results"

cp Makefile "${HEDEF}/Makefile"
cp README.md "${HEDEF}/README.md"
cp "$RAPOR_YOLU" "${HEDEF}/docs/REPORT.pdf"

# Kaynak kod dosyalarını (.c ve .h) dizin yapısını koruyarak kopyala
(cd src && find . -type f \( -name '*.c' -o -name '*.h' \) -print0 | xargs -0 -I{} cp --parents "{}" "${HEDEF}/src/")

# Yapılandırma dosyalarını kopyala
cp configs/*.txt "${HEDEF}/configs/"

# Terminal çıktılarını, özet CSV'yi ve -v 2 örnek olay loglarını kopyala
cp results/*_cikti.txt "${HEDEF}/results/"
for EK_DOSYA in results/ozet.csv results/ornek_olaylar.log results/ornek_deadlock.log; do
    if [[ -f "$EK_DOSYA" ]]; then
        cp "$EK_DOSYA" "${HEDEF}/results/"
    fi
done

rm -f "$CIKTI_ZIP"

if command -v zip >/dev/null 2>&1; then
    (cd "$GECICI_DIZIN" && zip -rq "${KOK_DIZIN}/${CIKTI_ZIP}" "$OGRENCI_NO")
elif command -v python3 >/dev/null 2>&1; then
    python3 - "$GECICI_DIZIN" "$OGRENCI_NO" "${KOK_DIZIN}/${CIKTI_ZIP}" << 'PYEOF'
import os
import sys
import zipfile

kok, ogrenci_no, zip_yolu = sys.argv[1], sys.argv[2], sys.argv[3]
hedef_kok = os.path.join(kok, ogrenci_no)

with zipfile.ZipFile(zip_yolu, "w", compression=zipfile.ZIP_DEFLATED) as zf:
    for dizin, _, dosyalar in os.walk(hedef_kok):
        for dosya in sorted(dosyalar):
            tam = os.path.join(dizin, dosya)
            goreli = os.path.relpath(tam, kok)
            zf.write(tam, goreli)
PYEOF
else
    echo "Hata: 'zip' veya 'python3' aracı bulunamadı; arşiv oluşturulamadı." >&2
    exit 1
fi

echo "Teslim arşivi oluşturuldu: ${CIKTI_ZIP}"
echo "İçerik özeti (${OGRENCI_NO}/):"
(cd "$GECICI_DIZIN" && find "$OGRENCI_NO" -type f | sort)
