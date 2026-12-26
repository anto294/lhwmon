#!/usr/bin/env bash
# The tools that make the AppImage, each checked against the sum of the one
# we know: what changes on their side does not get into a release by itself.
#
#   ci/appimage-tools.sh get <x86_64|aarch64> <folder>   puts them there:
#                         linuxdeploy, linuxdeploy-plugin-qt and runtime
#   ci/appimage-tools.sh newer    prints the ones that have a newer version
#                         (needs gh); the weekly audit does
#
# To move to a newer one: its tag here, then the sums of its files, and a
# look at what the AppImage holds before and after.
set -euo pipefail

linuxdeploy=1-alpha-20251107-1
# The last with a number, of February 2025, leaves out what Qt needs on
# Wayland. This is the build of 2026-08-22, commit 9b9fca1: once there is a
# newer one in its place the sum does not match, and the build stops here.
plugin_qt=continuous
runtime=20251108

sums() {
  cat <<'SUMS'
c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d linuxdeploy-x86_64.AppImage
620095110d693282b8ebeb244a95b5e911cf8f65f76c88b4b47d16ae6346fcff linuxdeploy-aarch64.AppImage
cfc1055b2b9dbc08412b579f20990b7b41a17b61beaa5847dc9477c96c9e9617 linuxdeploy-plugin-qt-x86_64.AppImage
d5b5a9020065cefda8c7af7c9500f686b23640eac50c88201a81752c6ee2e49c linuxdeploy-plugin-qt-aarch64.AppImage
2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d runtime-x86_64
00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444 runtime-aarch64
SUMS
}

sum_of() { sums | awk -v name="$1" '$2 == name { print $1 }'; }

get() {  # <file> <repository> <tag> <name there>
  local want
  want=$(sum_of "$4")
  [ -n "$want" ] || { echo "no sum for $4" >&2; exit 1; }
  # Already there (a cache), and the right one.
  if ! sha256sum --check --status <<< "$want  $1" 2>/dev/null; then
    curl -fsSL --retry 3 -o "$1" "https://github.com/$2/releases/download/$3/$4"
    sha256sum --check --quiet <<< "$want  $1" || {
      rm -f "$1"
      echo "$2 $3: $4 is not the one we know (see $0)" >&2
      exit 1
    }
  fi
  chmod +x "$1"
}

newer() {  # <repository> <tag> <a file of it>
  local latest
  if [ "$2" = continuous ]; then
    latest=$(gh api "repos/$1/releases/tags/$2" --jq ".assets[] | select(.name == \"$3\") | .digest")
    [ "$latest" = "sha256:$(sum_of "$3")" ] || echo "$1: another build of $3 ($latest)"
  else
    latest=$(gh api "repos/$1/releases" --jq '[.[].tag_name | select(. != "continuous" and . != "old")][0]')
    [ "$latest" = "$2" ] || echo "$1: $latest (here $2)"
  fi
}

case "${1:-}" in
  get)
    arch="$2" dir="$3"
    mkdir -p "$dir"
    get "$dir/linuxdeploy" linuxdeploy/linuxdeploy "$linuxdeploy" "linuxdeploy-$arch.AppImage"
    get "$dir/linuxdeploy-plugin-qt" linuxdeploy/linuxdeploy-plugin-qt "$plugin_qt" "linuxdeploy-plugin-qt-$arch.AppImage"
    get "$dir/runtime" AppImage/type2-runtime "$runtime" "runtime-$arch" ;;
  newer)
    newer linuxdeploy/linuxdeploy "$linuxdeploy" linuxdeploy-x86_64.AppImage
    newer linuxdeploy/linuxdeploy-plugin-qt "$plugin_qt" linuxdeploy-plugin-qt-x86_64.AppImage
    newer AppImage/type2-runtime "$runtime" runtime-x86_64 ;;
  *)
    echo "usage: $0 get <x86_64|aarch64> <folder> | newer" >&2; exit 2 ;;
esac
