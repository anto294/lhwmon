#!/usr/bin/env bash
# Makes the frozen code of the score from jobs.cpp and compiler.cpp:
# x86-64-v3.s, x86-64-v1.s and aarch64.s. To be run again only for a new scale
# (docs/SCORE.md): a compiler that writes other instructions gives other results.
#
#   src/core/score/freeze.sh            in Debian 13, with g++ (14.2)
#   src/core/score/freeze.sh aarch64    the same, with g++-aarch64-linux-gnu
set -euo pipefail
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# No library is called and nothing is unwound; the marks that indirect jumps
# land on (endbr64, bti) stay, or a whole program loses that protection.
flags=(-std=c++17 -O2 -ffp-contract=off -fno-math-errno -fPIE -fno-plt -fomit-frame-pointer -fno-stack-protector
       -fno-asynchronous-unwind-tables -fno-exceptions -fno-rtti -fno-ident -fno-tree-loop-distribute-patterns)

freeze() {  # <compiler> <variant> <file> <options>...
  local compiler=$1 variant=$2 file=$3
  shift 3
  "$compiler" "${flags[@]}" "$@" "-DLHW_SCORE_VARIANT=$variant" -S jobs.cpp -o "$work/jobs.s"
  "$compiler" "${flags[@]}" "$@" "-DLHW_SCORE_VARIANT=$variant" -DLHW_SCORE_FREEZE -S compiler.cpp -o "$work/compiler.s"
  {
    echo "# Made once by freeze.sh from jobs.cpp and compiler.cpp, and never to be made again for the same scale."
    # The copies of the compiler: one, with a number after each of its names.
    echo "	.irp	copy, $(seq -s ', ' 0 31)"
    sed -E -e '/^\t\.file\t/d' -e '/^\t\.section\t\.note\./,$d' -e 's/(\.L[A-Z]*[0-9]+)/\1_\\copy/g' \
      -e 's/(_ZN12_GLOBAL__N_1[A-Za-z0-9_]+)/\1_\\copy/g' -e "s/(lhw_score_copy_${variant}_)0/\1\\\\copy/g" "$work/compiler.s"
    echo "	.endr"
    sed -E '/^\t\.file\t/d' "$work/jobs.s"
  } > "$file"
  "$compiler" -c "$file" -o "$work/frozen.o"
  if "${compiler/%g++/nm}" -u "$work/frozen.o" | grep -v _GLOBAL_OFFSET_TABLE_; then
    echo "$file calls a library" >&2
    exit 1
  fi
}

if [ "${1:-x86-64}" = aarch64 ]; then
  freeze aarch64-linux-gnu-g++ arm aarch64.s -march=armv8-a -mbranch-protection=standard
else
  freeze g++ v3 x86-64-v3.s -march=x86-64-v3 -mtune=generic -fcf-protection=full
  freeze g++ v1 x86-64-v1.s -march=x86-64 -mtune=generic -fcf-protection=full
fi
