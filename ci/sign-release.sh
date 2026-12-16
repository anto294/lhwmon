#!/usr/bin/env bash
# Writes SHA256SUMS and its signature for the files of a release:
#
#   ci/sign-release.sh <folder> <version> <private key, PEM>
#
# An AppImage replaces itself only with a file listed in a SHA256SUMS signed
# with this key (src/core/Updates.h). The first line names the version, so
# that an old release cannot be passed off as a new one; sha256sum skips it.
# The signature is Ed25519, in base64. To check it by hand:
#
#   base64 -d SHA256SUMS.sig > sig
#   openssl pkeyutl -verify -rawin -pubin -inkey packaging/appimage/update-key.pub \
#     -in SHA256SUMS -sigfile sig
#
# LHWMON_UPDATE_KEY names another public key to check against, for tests.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
dir=$1 version=$2 key=$3
public=${LHWMON_UPDATE_KEY:-$root/packaging/appimage/update-key.pub}

# The key every AppImage out there trusts: signing with another one would
# leave them all behind.
if [ "$(openssl pkey -in "$key" -pubout)" != "$(openssl pkey -pubin -in "$public" -pubout)" ]; then
  echo "the private key is not the one of $public" >&2
  exit 1
fi

cd "$dir"
rm -f SHA256SUMS SHA256SUMS.sig
sums=$(sha256sum -- *)
printf '# lhwmon %s\n%s\n' "$version" "$sums" > SHA256SUMS
sig=$(mktemp)
trap 'rm -f "$sig"' EXIT
openssl pkeyutl -sign -rawin -inkey "$key" -in SHA256SUMS -out "$sig"
openssl pkeyutl -verify -rawin -pubin -inkey "$public" -in SHA256SUMS -sigfile "$sig"
base64 -w0 "$sig" > SHA256SUMS.sig
sha256sum --quiet -c SHA256SUMS
