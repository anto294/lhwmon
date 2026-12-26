#!/usr/bin/env bash
# Runs an AppImage in a container of another distribution than the one it was
# built on, with only the libraries every desktop has and it leaves out:
#
#   ci/test-appimage.sh dist/lhwmon-linux-x86_64.AppImage
set -euo pipefail

appimage="$(realpath "$1")"
if command -v apt-get >/dev/null; then
  export DEBIAN_FRONTEND=noninteractive
  ci/apt-mirror.sh
  apt-get update
  apt-get install -y --no-install-recommends ca-certificates fontconfig libcom-err2 libegl1 libfontconfig1 \
    libfreetype6 libgl1 libgpg-error0 libharfbuzz0b libopengl0 libx11-6 libx11-xcb1
elif command -v dnf >/dev/null; then
  dnf -y install ca-certificates fontconfig freetype harfbuzz libcom_err libglvnd-egl libglvnd-glx \
    libglvnd-opengl libgpg-error libX11 libX11-xcb
else
  pacman -Syu --noconfirm ca-certificates fontconfig freetype2 harfbuzz libglvnd libgpg-error libx11
fi

export QT_QPA_PLATFORM=offscreen APPIMAGE_EXTRACT_AND_RUN=1
# Not from the folder of the file: Qt looks for libraries in the current one.
cd "$(mktemp -d)"
"$appimage" --version

# The check for updates works with the system's certificates and the OpenSSL
# in the AppImage (any answer of GitHub will do, and is asked for again, as in
# ci/test-package.sh)...
reached=
for pause in 15 30 0; do
  rm -f loaded.*
  LD_DEBUG=files LD_DEBUG_OUTPUT="$PWD/loaded" "$appimage" --check-update >answer 2>&1 || true
  cat answer
  if grep -qE 'up to date|is available|HTTP (403|429|5[0-9][0-9])' answer; then reached=1; break; fi
  sleep "$pause"
done
[ -n "$reached" ] || { echo "the check for updates does not work" >&2; exit 1; }
# ...and with no other: two in one process do not go together.
used=$(cat loaded.* | sed -nE 's/.*calling init: (.*\/lib(ssl|crypto)\.so[^ ]*).*/\1/p' | sort -u)
echo "$used"
if [ "$(wc -l <<< "$used")" -ne 2 ] || grep -qv '/appimage_extracted_' <<< "$used"; then
  echo "OpenSSL is not only the one of the AppImage" >&2
  exit 1
fi

"$appimage" --report "$PWD/report.json"
test -s report.json
"$appimage" --screenshot "$PWD/window.png"
test -s window.png
echo "ran: $(basename "$appimage")"
