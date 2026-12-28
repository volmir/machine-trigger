#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
for timeout in 0 3000; do
  "${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic \
    -DMACHINE_MAX_STROKE_MS="$timeout" -I. test_firmware.cpp -o "$tmp/test"
  "$tmp/test"
done
