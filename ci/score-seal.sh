#!/usr/bin/env bash
# Makes what one build of lhwmon seals the scores with (docs/SCORE.md): a key of
# its own, kept nowhere else, and the project's signature that says which
# version and package it belongs to. Prints the text CMake takes as
# LHWMON_SCORE_SEAL.
#
#   ci/score-seal.sh <version> <package> <the project's private key, PEM>
#
# In a workflow, with the key in SCORE_AUTHORITY_KEY:
#
#   ci/score-seal.sh env <package>
#
# puts it in the environment of the steps that follow, hidden from the logs.
# Without the key nothing is sealed, and lhwmon says so.
#
# LHWMON_SCORE_AUTHORITY names another public key to check against, for tests.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
public=${LHWMON_SCORE_AUTHORITY:-$root/packaging/score/authority.pub}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

if [ "$1" = env ]; then
  if [ -z "${SCORE_AUTHORITY_KEY:-}" ]; then
    echo "::notice::SCORE_AUTHORITY_KEY is not set: the scores of this build have no seal."
    exit 0
  fi
  (umask 077; printf '%s\n' "$SCORE_AUTHORITY_KEY" > "$work/authority.pem")
  seal=$("$0" "$("$root/ci/package-version.sh")" "$2" "$work/authority.pem")
  echo "::add-mask::$seal"
  echo "LHWMON_SCORE_SEAL=$seal" >> "$GITHUB_ENV"
  exit 0
fi

version=$1 package=$2 authority=$3
# The key every lhwmon trusts: with another one no seal would be good.
if [ "$(openssl pkey -in "$authority" -pubout)" != "$(openssl pkey -pubin -in "$public" -pubout)" ]; then
  echo "the private key is not the one of $public" >&2
  exit 1
fi

umask 077
openssl genpkey -algorithm ed25519 -out "$work/key.pem"
# The last 32 bytes of the two forms are the key itself (RFC 8410).
seed=$(openssl pkey -in "$work/key.pem" -outform DER | tail -c 32 | base64 -w0)
key=$(openssl pkey -in "$work/key.pem" -pubout -outform DER | tail -c 32 | base64 -w0)
printf 'lhwmon score key\n%s\n%s\n%s\n' "$version" "$package" "$key" > "$work/text"
openssl pkeyutl -sign -rawin -inkey "$authority" -in "$work/text" -out "$work/certificate"
echo "$version:$package:$seed:$(base64 -w0 "$work/certificate")"
