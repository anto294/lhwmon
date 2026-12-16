#!/usr/bin/env bash
# Gets a container image from Docker Hub:
#
#   ci/pull-image.sh debian:trixie
#
# GitHub's runners sign in to Docker Hub on their own. When that is refused,
# the image, which is public, is taken without signing in.
set -euo pipefail

image="$1"
no_account=$(mktemp -d)
trap 'rm -rf "$no_account"' EXIT
for pause in 20 60 0; do
  docker pull -q "$image" && exit 0
  DOCKER_CONFIG="$no_account" docker pull -q "$image" && exit 0
  sleep "$pause"
done
exit 1
