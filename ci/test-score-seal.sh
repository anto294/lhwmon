#!/usr/bin/env bash
# Checks what the scores are sealed with, on every push rather than on the day
# of a release: that ci/score-seal.sh works with this openssl, that its
# certificate says what it should, and that it refuses a key nobody trusts.
# With the path of lhwcore_tests, also that lhwmon takes such a seal.
#
#   ci/test-score-seal.sh [lhwcore_tests]
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

openssl genpkey -algorithm ed25519 -out "$work/key.pem"
openssl pkey -in "$work/key.pem" -pubout -out "$work/key.pub"
export LHWMON_SCORE_AUTHORITY="$work/key.pub"
seal=$(ci/score-seal.sh 1.2.3 "deb-debian13" "$work/key.pem")
grep -qE '^1\.2\.3:deb-debian13:[A-Za-z0-9+/]{43}=:[A-Za-z0-9+/]{86}==$' <<< "$seal"
# Another one each time.
[ "$seal" != "$(ci/score-seal.sh 1.2.3 "deb-debian13" "$work/key.pem")" ]

# The certificate, checked by hand as docs/SCORE.md says: the public key comes
# from the seed, put back in the form openssl reads.
{ printf '\x30\x2e\x02\x01\x00\x30\x05\x06\x03\x2b\x65\x70\x04\x22\x04\x20'; cut -d: -f3 <<< "$seal" | base64 -d; } > "$work/build.der"
key=$(openssl pkey -inform DER -in "$work/build.der" -pubout -outform DER | tail -c 32 | base64 -w0)
printf 'lhwmon score key\n1.2.3\ndeb-debian13\n%s\n' "$key" > "$work/text"
cut -d: -f4 <<< "$seal" | base64 -d > "$work/certificate"
openssl pkeyutl -verify -rawin -pubin -inkey "$work/key.pub" -in "$work/text" -sigfile "$work/certificate" > /dev/null

openssl genpkey -algorithm ed25519 -out "$work/other.pem"
if ci/score-seal.sh 1.2.3 flatpak "$work/other.pem" 2> /dev/null; then
  echo "ci/score-seal.sh used a key nobody trusts" >&2
  exit 1
fi

# In a workflow: in the environment, and out of sight.
version=$(ci/package-version.sh)
: > "$work/env"
out=$(SCORE_AUTHORITY_KEY="$(cat "$work/key.pem")" GITHUB_ENV="$work/env" ci/score-seal.sh env flatpak-x86_64)
grep -q "^LHWMON_SCORE_SEAL=$version:flatpak-x86_64:" "$work/env"
[ "$out" = "::add-mask::$(sed 's/^LHWMON_SCORE_SEAL=//' "$work/env")" ]
: > "$work/env"
SCORE_AUTHORITY_KEY="" GITHUB_ENV="$work/env" ci/score-seal.sh env flatpak-x86_64 > /dev/null
[ ! -s "$work/env" ]

if [ -n "${1:-}" ]; then
  LHWMON_TEST_SEAL="$seal" LHWMON_TEST_AUTHORITY="$(openssl pkey -in "$work/key.pem" -pubout -outform DER | tail -c 32 | base64 -w0)" \
    "$1" score_seal_of_the_script
fi

# The key lhwmon trusts is the published one, once there is one.
published=$(openssl pkey -pubin -in packaging/score/authority.pub -outform DER 2> /dev/null | tail -c 32 | od -An -v -tx1 | tr -d ' \n' || true)
trusted=$(sed -n '/kAuthority{/,/};/p' src/core/ScoreFile.cpp | grep -oE '0x[0-9a-f]{2}' | sed 's/0x//' | tr -d '\n' || true)
if [ "$published" != "$trusted" ]; then
  echo "scoreAuthority() in src/core/ScoreFile.cpp is not packaging/score/authority.pub" >&2
  exit 1
fi
echo "Seal of the scores: fine"
