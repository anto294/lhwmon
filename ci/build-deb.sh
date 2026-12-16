#!/usr/bin/env bash
# Builds the .deb inside a Debian or Ubuntu container, from the repository
# mounted as the working directory, and writes it to dist/.
#
#   ci/build-deb.sh <suffix> [snapshot]
#
# <suffix> names the distribution in the package version (debian13,
# ubuntu24.04), so one release can carry a .deb for each: 0.5.0-1~debian13.
set -euo pipefail

suffix="$1"
snapshot="${2:-}"
export DEBIAN_FRONTEND=noninteractive

ci/apt-mirror.sh
apt-get update
apt-get install -y --no-install-recommends \
  build-essential devscripts equivs lintian git ca-certificates
# The checkout belongs to the runner's user, not root.
git config --global --add safe.directory "$PWD"

version=$(ci/package-version.sh)
debversion="$version${snapshot:++$snapshot}-1~$suffix"

workdir=$(mktemp -d)
git archive --format=tar --prefix="lhwmon-$version/" HEAD | tar -x -C "$workdir"
src="$workdir/lhwmon-$version"
cp -r packaging/debian "$src/debian"
sed -i "1s/^lhwmon ([^)]*)/lhwmon ($debversion)/" "$src/debian/changelog"

cd "$src"
mk-build-deps --install --remove \
  --tool 'apt-get -y --no-install-recommends' debian/control
dpkg-buildpackage -b -us -uc
cd - >/dev/null

deb="$workdir/lhwmon_${debversion}_$(dpkg --print-architecture).deb"
dpkg-deb --info "$deb"
dpkg-deb --contents "$deb"
lintian --fail-on error --display-info "$deb"

mkdir -p dist
cp "$deb" dist/
