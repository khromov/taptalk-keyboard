#!/usr/bin/env bash
# Regenerate the UI's fonts and icons: main/ui/assets/halo.conf -> main/ui/src/halo_assets.{h,cpp}.
#
#   tools/ui_assets.sh
#
# The generator is HaloWatch's own tools/halo_assets.py, run from the submodule. It needs numpy and Pillow, which go
# into a private virtualenv under build/ so nothing is installed system-wide. Fonts are downloaded on first use into
# the submodule's tools/fonts/ (ignored by its .gitignore, so the submodule stays clean): Google Sans Flex and
# Font Awesome Solid by the generator itself, Font Awesome Brands here because the generator does not know it.
#
# The output is committed, so a normal build needs none of this.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
HALO="${REPO_ROOT}/third_party/HaloWatch"
VENV="${REPO_ROOT}/build/assets-venv"

[ -f "${HALO}/tools/halo_assets.py" ] || {
  echo "error: ${HALO} is empty. Run: git submodule update --init third_party/HaloWatch" >&2
  exit 1
}

if [ ! -x "${VENV}/bin/python" ]; then
  python3 -m venv "${VENV}"
  "${VENV}/bin/pip" install --quiet numpy pillow
fi

BRANDS="${HALO}/tools/fonts/fa-brands-400.ttf"
if [ ! -f "${BRANDS}" ]; then
  mkdir -p "$(dirname "${BRANDS}")"
  echo "  downloading fa-brands-400.ttf"
  curl -fsSL -o "${BRANDS}" \
    "https://raw.githubusercontent.com/FortAwesome/Font-Awesome/6.x/webfonts/fa-brands-400.ttf"
fi

"${VENV}/bin/python" "${HALO}/tools/halo_assets.py" "${REPO_ROOT}/main/ui"
