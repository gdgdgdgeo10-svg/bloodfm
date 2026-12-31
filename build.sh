#!/bin/bash
set -eu
# Blood's C compiler invocation does not inherit pkg-config include paths.
trap 'rm -f -- places.generated.c' EXIT
clang -E -P $(pkg-config --cflags gtk+-3.0) places.c -o places.generated.c
BLOOD_CPU=generic blood build foliofm.main -o foliofm
