#!/usr/bin/env bash
# Reproduce the CI release image locally, into web/static/firmware/.
#
# CI is the source of truth (.github/workflows/deploy-pages.yml); this exists so
# you can inspect the exact bytes before they are published. It lands where
# web/static/manifest.json points, so `npm run dev` (or `npm run build` and
# `npm run preview`) in web/ serves it, and the site's installer flashes it.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

VERSION="1.0.0"
BUILD="build"
# For the V2 board (CO5300 + CST820); see docs/hardware.md.
OUT="web/static/firmware/vocakey-v${VERSION}-esp32s3-merged.bin"

if [ -f main/secrets.h ]; then
  echo "error: main/secrets.h is present. A binary built from this tree would embed" >&2
  echo "       your Wi-Fi password and API key. Move it aside first." >&2
  exit 1
fi

# The display engine is built from the third_party/HaloWatch submodule, and CI
# checks out the commit this tree records. Anything else builds an image CI
# would not publish.
HALO="third_party/HaloWatch"
case "$(git submodule status -- "${HALO}")" in
  -*)
    echo "error: ${HALO} is not checked out. Run: git submodule update --init" >&2
    exit 1
    ;;
  +*)
    echo "error: ${HALO} is not at the commit this tree records." >&2
    echo "       Run 'git submodule update', or commit the submodule's new commit first." >&2
    exit 1
    ;;
  U*)
    echo "error: ${HALO} has merge conflicts." >&2
    exit 1
    ;;
esac
if [ -n "$(git -C "${HALO}" status --porcelain --untracked-files=no)" ]; then
  echo "error: ${HALO} has local changes. The submodule is never edited:" >&2
  echo "       changes to Halo go in components/halo/patches/." >&2
  exit 1
fi

# The build stamps "-dirty" into the version (CMakeLists.txt) for uncommitted
# changes, the submodule's included; CI builds a clean checkout.
if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
  echo "warning: uncommitted changes. This image's version ends in -dirty, and its" >&2
  echo "         bytes will not match what CI publishes from the same commit." >&2
fi

tools/idf.sh build

mkdir -p web/static/firmware
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp \
  --tmpfs "/opt/esp/root_managed_components:rw,uid=$(id -u),gid=$(id -g),mode=0755" \
  -v "${REPO_ROOT}:/project" -w /project espressif/idf:v6.1.1 bash -lc "
esptool --chip esp32s3 merge-bin \
  -o ${OUT} \
  --flash-mode dio --flash-freq 80m --flash-size 16MB \
  0x0     ${BUILD}/bootloader/bootloader.bin \
  0x8000  ${BUILD}/partition_table/partition-table.bin \
  0xf000  ${BUILD}/ota_data_initial.bin \
  0x20000 ${BUILD}/vocakey.bin"

echo
ls -l "${OUT}"
echo "flash at offset 0x0; ESP Web Tools reads web/static/manifest.json"
echo "to install it from the browser: cd web && npm run dev, then open the page it prints"
