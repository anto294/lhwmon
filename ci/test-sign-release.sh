#!/usr/bin/env bash
# Checks what a release is signed with, on every push rather than on the day
# of the release: that ci/sign-release.sh works with this openssl, refuses a
# key that is not the published one, and that the app trusts the published
# one.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

openssl genpkey -algorithm ed25519 -out "$work/key.pem"
openssl pkey -in "$work/key.pem" -pubout -out "$work/key.pub"
mkdir "$work/release"
echo one > "$work/release/one.AppImage"
echo two > "$work/release/two_1.0-1.debian13_amd64.deb"
LHWMON_UPDATE_KEY="$work/key.pub" ci/sign-release.sh "$work/release" 1.0 "$work/key.pem"
[ "$(head -n1 "$work/release/SHA256SUMS")" = "# lhwmon 1.0" ]
[ "$(wc -l < "$work/release/SHA256SUMS")" = 3 ]
[ "$(base64 -d "$work/release/SHA256SUMS.sig" | wc -c)" = 64 ]

if ci/sign-release.sh "$work/release" 1.0 "$work/key.pem" 2> /dev/null; then
  echo "ci/sign-release.sh signed with a key nobody trusts" >&2
  exit 1
fi

published=$(openssl pkey -pubin -in packaging/appimage/update-key.pub -outform DER | tail -c 32 | od -An -v -tx1 | tr -d ' \n')
trusted=$(sed -n '/kKey{/,/};/p' src/core/Updates.cpp | grep -oE '0x[0-9a-f]{2}' | sed 's/0x//' | tr -d '\n')
if [ "$published" != "$trusted" ]; then
  echo "updateKey() in src/core/Updates.cpp is not packaging/appimage/update-key.pub" >&2
  exit 1
fi
echo "Release signing: fine"
