#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
# Test the unmodified shipping configuration as well as overrides.
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic \
  -I. test_firmware.cpp -o "$tmp/test"
"$tmp/test"
for timeout in 0 3000; do
  "${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic \
    -DMACHINE_MAX_STROKE_MS="$timeout" -I. test_firmware.cpp -o "$tmp/test"
  "$tmp/test"
done
# A second wiring convention: active-low endpoint and direction outputs.
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic \
  -DMACHINE_MAX_STROKE_MS=3000 -DMACHINE_SENSOR_ACTIVE_LEVEL=LOW \
  -DMACHINE_OUTPUT_ACTIVE_LEVEL=LOW -I. test_firmware.cpp -o "$tmp/test"
"$tmp/test"
