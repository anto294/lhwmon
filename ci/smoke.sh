#!/usr/bin/env bash
# Starts the real app, without a display, on the hardware of this computer:
# every page, with a picture of it (smoke-*.png, in the current folder), then
# the stability tests and the benchmarks, short. It catches crashes on machines
# with few or no sensors, no DMI, no graphics card.
#
#   ci/smoke.sh build/lhwmon
set -euo pipefail

app=$(realpath "$1")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export app work QT_QPA_PLATFORM=offscreen LC_ALL=C.UTF-8

# run <name> <seconds at most> <arguments of lhwmon>...
# With settings and caches of its own, for several run at once. What it says is
# shown only if it fails.
run() {
  local name=$1 limit=$2 home=$work/$1 status=0
  shift 2
  mkdir -p "$home"/{config,data,state,cache,runtime}
  chmod 700 "$home/runtime"
  env XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_STATE_HOME="$home/state" \
    XDG_CACHE_HOME="$home/cache" XDG_RUNTIME_DIR="$home/runtime" \
    timeout "$limit" "$app" "$@" --screenshot "$PWD/smoke-$name.png" >"$home/log" 2>&1 || status=$?
  if [ "$status" -ne 0 ] || [ ! -s "smoke-$name.png" ] || grep -q 'Unknown page' "$home/log"; then
    echo "FAILED $name (exit $status): lhwmon $*"
    cat "$home/log"
    return 1
  fi
  echo "ok $name"
}
export -f run

# The pages are those the app names in its help; the tabs are listed here, but
# fans/tuning, which is there only with a fan to tune: the interface tests have one.
pages=$("$app" --help | tr -s ' \n' ' ' | sed -n 's/.*Page to open: \([a-z, -]*\); a tab too.*/\1/p' | tr -d ',')
[ -n "$pages" ] || { echo "no list of the pages in --help" >&2; exit 1; }
tabs="processor/details processor/security memory/modules memory/details graphics/details graphics/monitors
  storage/health storage/drives network/addresses network/adapters board/boot board/platform devices/pci devices/usb
  power/batteries power/settings os/kernel os/modules os/boots settings/tray"

# Eight at a time: most of it is waiting for the readings.
# shellcheck disable=SC2016 # for the shell that xargs starts
{
  for page in $pages $tabs; do echo "expert $page"; done
  for page in summary graphs stability; do echo "basic $page --interval 250"; done
} | xargs -P 8 -L 1 bash -c 'name=${2//\//-}
  [ "$1" = expert ] || name=$name-$1
  run "$name" 60 --mode "$1" --page "$2" "${@:3}"' page

# One after the other, for they need the whole processor. Every load must run
# and find no errors (exit 0); then transforms, linear algebra, core by core.
run stability-results 60 --mode expert --stability-test 6
for preset in heat large power cores variable; do
  run "stability-$preset" 60 --mode expert --stability-preset "$preset" --stability-test 5
done
# Every benchmark must run and check its own results.
run benchmark-results 120 --mode expert --benchmark
