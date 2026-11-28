#!/usr/bin/env bash
# Run idf.py inside the pinned ESP-IDF container.
#
#   tools/idf.sh build
#   tools/idf.sh size
#   tools/idf.sh menuconfig
#
# Board revision comes from TAPTALK_BOARD (default v1). Each revision builds in
# its own directory: build/ for v1, build-v2/ for v2.
#
#   TAPTALK_BOARD=v2 tools/idf.sh build
#
# Flashing is NOT possible through this script: Docker Desktop on macOS cannot
# pass a USB serial device into the container. Build here, flash with
# tools/flash.sh on the host.
set -euo pipefail

IMAGE="espressif/idf:v5.5.6"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# The component manager (2.5 and later) keeps IDF's own root-level
# dependencies under $IDF_TOOLS_PATH, /opt/esp in the image, which only root
# can write. We run as the calling user so build output stays theirs, so give
# it a writable scratch directory there.
ROOT_COMPONENTS=(--tmpfs "/opt/esp/root_managed_components:rw,uid=$(id -u),gid=$(id -g),mode=0755")

BOARD="${TAPTALK_BOARD:-v1}"
case "${BOARD}" in
  v1) BUILD_DIR="build" ;;
  v2) BUILD_DIR="build-v2" ;;
  *)  echo "error: TAPTALK_BOARD='${BOARD}'; expected v1 or v2" >&2; exit 2 ;;
esac

case "${1:-}" in
  flash|monitor|erase-flash|erase_flash)
    echo "error: '$1' needs the USB device, which Docker on macOS cannot see." >&2
    echo "       Build with 'tools/idf.sh build', then run 'tools/flash.sh'." >&2
    exit 2
    ;;
esac

exec docker run --rm -t \
  -v "${REPO_ROOT}:/project" \
  -w /project \
  -u "$(id -u):$(id -g)" \
  -e HOME=/tmp \
  "${ROOT_COMPONENTS[@]}" \
  "${IMAGE}" \
  idf.py -B "${BUILD_DIR}" -DTAPTALK_BOARD="${BOARD}" "$@"
