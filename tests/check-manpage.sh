#!/bin/sh
# Every long option of "lhwmon --help" must be documented in the manual
# page, and the manual page must name no option that is gone; groff, when
# present, must read the page without warnings.
#
#   tests/check-manpage.sh <lhwmon binary> <lhwmon.1>
set -eu

exe="$1"
page="$2"

# --help needs no display. Options are the same in every language.
help_opts=$("$exe" --help | sed -n 's/^  \(-[^ ]*, \)*\(--[a-z][a-z-]*\).*/\2/p' | sort -u)
# The option headings of the page (".TP" items), "\-" unescaped.
page_opts=$(sed 's/\\-/-/g' "$page" | awk '/^\.TP/ { getline; print }' \
  | grep -oE '(^|[ "])--[a-z][a-z-]*' | sed 's/^[ "]//' | sort -u)

status=0
for o in $help_opts; do
  echo "$page_opts" | grep -qx -- "$o" || { echo "$page: $o is not documented" >&2; status=1; }
done
for o in $page_opts; do
  echo "$help_opts" | grep -qx -- "$o" || { echo "$page: $o is not an option of lhwmon" >&2; status=1; }
done
[ -n "$help_opts" ] || { echo "no options in lhwmon --help" >&2; status=1; }

if command -v groff >/dev/null 2>&1; then
  warnings=$(groff -man -Tutf8 -ww -z "$page" 2>&1 || true)
  if [ -n "$warnings" ]; then
    echo "$warnings" >&2
    status=1
  fi
fi
exit $status
