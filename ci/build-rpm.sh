#!/usr/bin/env bash
# Builds the .rpm inside a Fedora container, from the repository mounted as
# the working directory, and writes it to dist/.
#
#   ci/build-rpm.sh [snapshot]
set -euo pipefail

snapshot="${1:-}"

dnf -y install rpm-build rpmlint git
# The checkout belongs to the runner's user, not root.
git config --global --add safe.directory "$PWD"
version=$(ci/package-version.sh)

top=$(mktemp -d)
mkdir -p "$top/SOURCES"
git archive --format=tar.gz --prefix="lhwmon-$version/" -o "$top/SOURCES/lhwmon-$version.tar.gz" HEAD

defines=(--define "_topdir $top")
[ -n "$snapshot" ] && defines+=(--define "snapshot $snapshot")

dnf -y builddep packaging/rpm/lhwmon.spec
rpmlint packaging/rpm/lhwmon.spec
rpmbuild -bb "${defines[@]}" packaging/rpm/lhwmon.spec

rpm=$(find "$top/RPMS" -name "lhwmon-$version-*.rpm" ! -name '*debug*' | head -n1)
rpm -qip "$rpm"
rpm -qlp "$rpm"
rpmlint "$rpm"

mkdir -p dist
cp "$rpm" dist/
