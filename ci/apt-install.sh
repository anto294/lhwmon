#!/usr/bin/env bash
# Installs packages of Debian or Ubuntu, on GitHub's computers and in containers:
#
#   ci/apt-install.sh --no-install-recommends cmake ninja-build
#
# The mirror beside GitHub's computers has hours when what takes it seconds takes
# a quarter of an hour. So the packages are fetched first, within a time, and
# what has come is kept for the next attempt, which asks Ubuntu's own servers.
set -euo pipefail

root=()
[ "$(id -u)" -eq 0 ] || root=(sudo)

apt() {  # <seconds at most, 0: any> <arguments of apt-get>...
  "${root[@]}" env DEBIAN_FRONTEND=noninteractive timeout "$1" \
    apt-get -o Acquire::Retries=3 -o Acquire::http::Timeout=20 -o Acquire::https::Timeout=20 "${@:2}"
}

# Microsoft's repository, there on GitHub's computers, has nothing we need and
# sometimes refuses requests, which fails the update.
"${root[@]}" rm -f /etc/apt/sources.list.d/microsoft-prod.*

first=1
for limit in ${APT_LIMITS:-240 480 0}; do
  if [ -z "$first" ]; then
    echo "::warning::the packages did not come: asking again, Ubuntu's own servers this time"
    "${root[@]}" find /etc/apt -type f \( -name '*.list' -o -name '*.sources' -o -name '*mirrors*' \) \
      -exec sed -i -E 's#azure\.(archive|ports)\.ubuntu\.com#\1.ubuntu.com#g' {} +
  fi
  first=
  if apt "$limit" update && apt "$limit" install -y --download-only "$@"; then
    apt 0 install -y "$@"
    exit
  fi
done
echo "the packages cannot be fetched" >&2
exit 1
