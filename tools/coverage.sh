#!/bin/sh
# Portable application/driver coverage, using gcovr 7.2 and GCC in Docker.
set -eu
output=tests/build/gcovr
mkdir -p "$output"
find "$output" -type f \( -name '*.gcda' -o -name '*.gcno' \) -delete
make -B -C tests test BUILD=build/gcovr CC=gcc CFLAGS='-std=c11 -O0 -g -Wall -Wextra -Werror --coverage'
gcovr --root . --filter 'firmware/(Devices/mpu6050|App/instrument|App/journal|Platform/perf|Platform/clock16)\.c$' \
  --json-summary "$output/coverage.json" --print-summary --fail-under-line 85 --fail-under-branch 70 "$output"
