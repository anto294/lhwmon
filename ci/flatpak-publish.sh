#!/usr/bin/env bash
# Builds the static site of the lhwmon Flatpak repository from the per-arch
# OSTree repositories flatpak-builder exported:
#
#   ci/flatpak-publish.sh <site-dir> <base-url> <gpg-key-id> <arch-repo>...
#
# <site-dir>/repo        signed OSTree repository (summary, appstream, deltas)
# <site-dir>/lhwmon.flatpakrepo   for "flatpak remote-add"
# <site-dir>/lhwmon.flatpakref    for one-click install (software centres)
# <site-dir>/index.html  how to install
#
# The key must be in the default GnuPG home or in $GNUPGHOME.
set -euo pipefail

site=$1 base=${2%/} key=$3
shift 3
app=io.github.anto294.lhwmon
here=$(cd "$(dirname "$0")/.." && pwd)
homedir=${GNUPGHOME:-$HOME/.gnupg}

rm -rf "$site"
mkdir -p "$site"
ostree init --mode=archive-z2 --repo="$site/repo"
for src in "$@"; do
  ostree --repo="$site/repo" pull-local "$src"
done

# Sign every app commit, then the summary and the appstream branches.
for ref in $(ostree --repo="$site/repo" refs | grep "^app/$app/"); do
  arch=$(cut -d/ -f3 <<<"$ref")
  branch=$(cut -d/ -f4 <<<"$ref")
  flatpak build-sign --arch="$arch" --gpg-sign="$key" --gpg-homedir="$homedir" "$site/repo" "$app" "$branch"
done
flatpak build-update-repo --gpg-sign="$key" --gpg-homedir="$homedir" \
  --title="lhwmon" --default-branch=stable --generate-static-deltas --prune "$site/repo"

gpgkey=$(gpg --homedir "$homedir" --export "$key" | base64 -w0)
cp "$here/img/icon/128.png" "$site/icon.png"

cat > "$site/lhwmon.flatpakrepo" <<REPO
[Flatpak Repo]
Title=lhwmon
Url=$base/repo/
Homepage=https://github.com/anto294/lhwmon
Comment=System information and live hardware sensors for Linux
Icon=$base/icon.png
DefaultBranch=stable
GPGKey=$gpgkey
REPO

cat > "$site/lhwmon.flatpakref" <<REF
[Flatpak Ref]
Name=$app
Branch=stable
Title=lhwmon
Url=$base/repo/
SuggestRemoteName=lhwmon
Homepage=https://github.com/anto294/lhwmon
Icon=$base/icon.png
RuntimeRepo=https://dl.flathub.org/repo/flathub.flatpakrepo
IsRuntime=false
GPGKey=$gpgkey
REF

version=$(sed -n 's/.*<release version="\([^"]*\)".*/\1/p' "$here/packaging/linux/$app.metainfo.xml" | head -1)
sed -e "s|@BASE@|$base|g" -e "s|@VERSION@|$version|g" "$here/packaging/flatpak/index.html.in" > "$site/index.html"
# Served as is: no Jekyll processing of the OSTree files.
touch "$site/.nojekyll"
