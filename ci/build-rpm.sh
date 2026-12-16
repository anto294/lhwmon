#!/usr/bin/env bash
# Builds the .rpm inside a Fedora or openSUSE container, from the repository
# mounted as the working directory, and writes it to dist/.
#
#   ci/build-rpm.sh <suffix> [snapshot]
#
# On openSUSE, <suffix> (tumbleweed, leap16.0) names the distribution in the
# package's release, as Fedora's own .fcN does.
set -euo pipefail

suffix="$1"
snapshot="${2:-}"

suse=""
if command -v zypper >/dev/null; then
  suse=1
  zypper --non-interactive --gpg-auto-import-keys refresh
  # Tumbleweed images lag behind the repository: move to one snapshot.
  [ "$suffix" = tumbleweed ] && zypper --non-interactive dist-upgrade
  zypper --non-interactive install rpm-build rpmlint git tar gzip findutils
else
  dnf -y install rpm-build rpmlint git
fi
# The checkout belongs to the runner's user, not root.
git config --global --add safe.directory "$PWD"
version=$(ci/package-version.sh)

top=$(mktemp -d)
mkdir -p "$top/SOURCES"
git archive --format=tar.gz --prefix="lhwmon-$version/" -o "$top/SOURCES/lhwmon-$version.tar.gz" HEAD

defines=(--define "_topdir $top")
[ -n "$snapshot" ] && defines+=(--define "snapshot $snapshot")

if [ -n "$suse" ]; then
  defines+=(--define "dist .$suffix")
  rpmspec -q --buildrequires "${defines[@]}" packaging/rpm/lhwmon.spec |
    tr '\n' '\0' | xargs -0 zypper --non-interactive install
else
  dnf -y builddep packaging/rpm/lhwmon.spec
  rpmlint packaging/rpm/lhwmon.spec
fi
rpmbuild -bb "${defines[@]}" packaging/rpm/lhwmon.spec

rpm=$(find "$top/RPMS" -name "lhwmon-$version-*.rpm" ! -name '*debug*' | head -n1)
rpm -qip "$rpm"
rpm -qlp "$rpm"
# openSUSE's rpmlint also enforces its distribution's own reviews (every
# polkit action on its list): shown there, not a failure.
if [ -n "$suse" ]; then rpmlint "$rpm" || true; else rpmlint "$rpm"; fi

mkdir -p dist
cp "$rpm" dist/
