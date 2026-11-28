#!/usr/bin/env bash
# Reproduce the CI release image locally, into web/firmware/.
#
# CI is the source of truth (.github/workflows/deploy-pages.yml); this exists so
# you can inspect the exact bytes before they are published.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

VERSION="0.2.0"
BOARD="${TAPTALK_BOARD:-v1}"
case "${BOARD}" in
  v1) BUILD="build" ;;
  v2) BUILD="build-v2" ;;
  *)  echo "error: TAPTALK_BOARD='${BOARD}'; expected v1 or v2" >&2; exit 2 ;;
esac
OUT="web/firmware/taptalk-v${VERSION}-esp32s3-${BOARD}-merged.bin"

if [ -f main/secrets.h ]; then
  echo "error: main/secrets.h is present. A binary built from this tree would embed" >&2
  echo "       your Wi-Fi password and API key. Move it aside first." >&2
  exit 1
fi

TAPTALK_BOARD="${BOARD}" tools/idf.sh build

mkdir -p web/firmware
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp \
  --tmpfs "/opt/esp/root_managed_components:rw,uid=$(id -u),gid=$(id -g),mode=0755" \
  -v "${REPO_ROOT}:/project" -w /project espressif/idf:v5.5.6 bash -lc "
esptool.py --chip esp32s3 merge_bin \
  -o ${OUT} \
  --flash_mode dio --flash_freq 80m --flash_size 16MB \
  0x0     ${BUILD}/bootloader/bootloader.bin \
  0x8000  ${BUILD}/partition_table/partition-table.bin \
  0xf000  ${BUILD}/ota_data_initial.bin \
  0x20000 ${BUILD}/taptalk-keyboard.bin"

echo
ls -l "${OUT}"
echo "flash at offset 0x0; ESP Web Tools reads web/manifest.json"
