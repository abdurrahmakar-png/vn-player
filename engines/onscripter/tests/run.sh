#!/bin/sh
# Builds and runs the archive test on the desktop (needs scripts/fetch-deps.sh first).
set -e
cd "$(dirname "$0")/../../.."
ONS=third_party/onscripter-jh
OUT=build/ons-tests
mkdir -p "$OUT"
# Some macOS Command Line Tools installs lack the C++ headers next to the compiler; use the SDK's.
if [ "$(uname)" = Darwin ]; then CXXFLAGS="$CXXFLAGS -isystem $(xcrun --show-sdk-path)/usr/include/c++/v1"; fi
c++ $CXXFLAGS -std=c++17 -w -g -fsanitize=address -DLINUX -I"$ONS" engines/onscripter/tests/archives.cpp \
    "$ONS"/NsaReader.cpp "$ONS"/SarReader.cpp "$ONS"/DirectReader.cpp "$ONS"/coding2utf16.cpp \
    "$ONS"/sjis2utf16.cpp -lbz2 -o "$OUT/archives"
"$OUT/archives" "$OUT"
