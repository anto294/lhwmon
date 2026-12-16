#!/usr/bin/env bash
# Inside an Ubuntu container, has apt use the mirror named by APT_MIRROR in
# place of archive.ubuntu.com and security.ubuntu.com:
#
#   APT_MIRROR=http://azure.archive.ubuntu.com/ubuntu ci/apt-mirror.sh
#
# Those names lead to many servers, which can be hours apart: a list from one
# then names packages that the next does not have yet. Without APT_MIRROR and on
# Debian it changes nothing, nor for arm64 up to 25.10, which is on
# ports.ubuntu.com.
set -euo pipefail

[ -n "${APT_MIRROR:-}" ] || exit 0
grep -qx ID=ubuntu /etc/os-release || exit 0

find /etc/apt -type f \( -name '*.list' -o -name '*.sources' \) \
  -exec sed -i -E "s#https?://(archive|security)\.ubuntu\.com/ubuntu/?#${APT_MIRROR%/}/#g" {} +
echo "apt uses $APT_MIRROR"
