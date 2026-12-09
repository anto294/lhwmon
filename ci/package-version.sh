#!/usr/bin/env bash
# Prints the version the system packages are built as.
#
#   ci/package-version.sh            -> 0.5.0             (the CMake project version)
#   ci/package-version.sh snapshot   -> git20261209.777101f, or nothing on a
#                                       commit tagged v<version>
#   ci/package-version.sh check      -> fails unless the Debian changelog, the
#                                       RPM spec and the PKGBUILD all name the
#                                       CMake version
set -euo pipefail
cd "$(dirname "$0")/.."

version=$(sed -n 's/^project(lhwmon VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -n "$version" ] || { echo "no version in CMakeLists.txt" >&2; exit 1; }

case "${1:-}" in
  "")
    echo "$version" ;;
  snapshot)
    if git describe --exact-match --tags --match "v$version" >/dev/null 2>&1; then
      exit 0
    fi
    echo "git$(git log -1 --format=%cd --date=format:%Y%m%d).$(git rev-parse --short=7 HEAD)" ;;
  check)
    deb=$(sed -n '1s/^lhwmon (\([^-]*\)-.*/\1/p' packaging/debian/changelog)
    rpm=$(sed -n 's/^Version:[[:space:]]*//p' packaging/rpm/lhwmon.spec)
    rpmlog=$(grep -m1 -A0 '^\* ' packaging/rpm/lhwmon.spec | sed 's/.* - \([^-]*\)-.*/\1/')
    aur=$(sed -n 's/^pkgver=//p' packaging/aur/PKGBUILD)
    status=0
    for pair in "debian/changelog:$deb" "rpm/lhwmon.spec Version:$rpm" "rpm/lhwmon.spec %changelog:$rpmlog" "aur/PKGBUILD:$aur"; do
      if [ "${pair##*:}" != "$version" ]; then
        echo "packaging/${pair%:*} says ${pair##*:}, CMakeLists.txt says $version" >&2
        status=1
      fi
    done
    exit $status ;;
  *)
    echo "usage: $0 [snapshot|check]" >&2; exit 2 ;;
esac
