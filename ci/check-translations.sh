#!/usr/bin/env bash
# Fails when a string in the sources has no Italian translation, or a plural
# no English forms: runs lupdate on copies of the .ts files, so the
# repository is left as it is.
set -euo pipefail
cd "$(dirname "$0")/.."

lupdate=${LUPDATE:-$(command -v lupdate6 || command -v lupdate || echo /usr/lib/qt6/bin/lupdate)}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

cp i18n/lhwmon_it.ts "$work/it.ts"
cp i18n/lhwmon_en.ts "$work/en.ts"
"$lupdate" -silent -no-obsolete -locations none src -ts "$work/it.ts"
"$lupdate" -silent -no-obsolete -locations none -pluralonly src -ts "$work/en.ts"

status=0
for f in it en; do
  missing=$(grep -c 'type="unfinished"' "$work/$f.ts" || true)
  if [ "$missing" -gt 0 ]; then
    echo "i18n/lhwmon_$f.ts: $missing string(s) to translate (run cmake --build <dir> --target lhwmon_lupdate):" >&2
    grep -B2 'type="unfinished"' "$work/$f.ts" | sed -n 's/.*<source>\(.*\)<\/source>.*/  \1/p' >&2
    status=1
  fi
done
exit $status
