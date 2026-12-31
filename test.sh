#!/bin/sh
set -eu
cd "$(dirname "$0")"
work="$(mktemp -d "${TMPDIR:-/tmp}/LimeBarTests.XXXXXX")"
trap 'rm -f "$work/check" && rmdir "$work"' EXIT
for file in test*.c; do
    "${CC:-cc}" -I. -std=c11 -O2 -Wall "$file" -lm -o "$work/check"
    "$work/check"
done
