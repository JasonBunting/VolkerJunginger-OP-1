#!/bin/sh
set -eu
source_dir=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
: "${OPUS_KIT:?OPUS_KIT required}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp -R "$source_dir/src" "$source_dir/vendor" "$source_dir/opus" "$source_dir/tests" "$source_dir/Makefile" "$tmp/"
export HITSMD_SHARED_INCLUDE="$source_dir/../fluke-suite/shared"
export HITSMD_LINK_INCLUDE="$source_dir/../fluke-suite/grip-release/Hits"
make -C "$tmp" test native-test
make -C "$tmp" clean
make -C "$tmp" test native-test \
    CXXFLAGS='-O1 -g -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all' \
    CC='clang -g -fsanitize=address,undefined -fno-sanitize-recover=all'
