#!/usr/bin/env bash
# Builds the AUR package inside an Arch Linux container, from the repository
# mounted as the working directory, and writes the package and its PKGBUILD
# and .SRCINFO (lhwmon-<version>-aur.tar.gz) to dist/.
#
#   ci/build-aur.sh            the current commit, checksums skipped
#   ci/build-aur.sh release    the tagged release from GitHub, with the
#                              PKGBUILD's checksum set to its tarball's
set -euo pipefail

mode="${1:-}"

pacman -Syu --noconfirm --needed base-devel git namcap
# The checkout belongs to the runner's user, not root.
git config --global --add safe.directory "$PWD"
version=$(ci/package-version.sh)

# makepkg refuses to run as root.
id builder >/dev/null 2>&1 || useradd -m builder
work=$(mktemp -d)
cp packaging/aur/PKGBUILD "$work/"
if [ "$mode" = release ]; then
  curl -fsSL -o "$work/lhwmon-$version.tar.gz" \
    "https://github.com/anto294/lhwmon/archive/v$version.tar.gz"
  sum=$(sha256sum "$work/lhwmon-$version.tar.gz" | cut -d' ' -f1)
  sed -i "s/^sha256sums=.*/sha256sums=('$sum')/" "$work/PKGBUILD"
  skip=()
else
  # The source makepkg would download, made from this commit instead.
  git archive --format=tar.gz --prefix="lhwmon-$version/" -o "$work/lhwmon-$version.tar.gz" HEAD
  skip=(--skipchecksums)
fi
chown -R builder "$work"

# makepkg installs what the PKGBUILD needs through sudo.
echo 'builder ALL=(ALL) NOPASSWD: /usr/bin/pacman' > /etc/sudoers.d/builder
cd "$work"
# With what the scores are sealed with, if this is a release.
sudo -u builder --preserve-env=LHWMON_SCORE_SEAL makepkg --syncdeps --noconfirm "${skip[@]}"
# The script runs as root: the file is meant to be written by it.
# shellcheck disable=SC2024
sudo -u builder makepkg --printsrcinfo > .SRCINFO
namcap PKGBUILD
pkg=$(find . -maxdepth 1 -name "lhwmon-$version-*.pkg.tar.zst" ! -name '*debug*' | head -n1)
namcap "$pkg"
pacman -Qip "$pkg"
pacman -Qlp "$pkg"
cd - >/dev/null

mkdir -p dist
cp "$work/$pkg" dist/
# What goes to the AUR: the PKGBUILD and its .SRCINFO, in a folder named
# after the package (a release asset cannot start with a dot).
mkdir -p "$work/aur/lhwmon"
cp "$work/PKGBUILD" "$work/.SRCINFO" "$work/aur/lhwmon/"
tar -C "$work/aur" -czf "dist/lhwmon-$version-aur.tar.gz" lhwmon
