#!/usr/bin/env bash
# Build the original OP-1 .opmod with the user's existing OPUS plugin kit.
# Usage: OPUS_KIT="/absolute/path/to/Opus Plugin Kit" OP1_BFIN_TOOLCHAIN="/absolute/toolchain" ./opus/build_opmod.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
KIT="${OPUS_KIT:?Set OPUS_KIT to the OPUS 2.69 Plugin Kit directory}"
KIT="$(cd "$KIT" && pwd)"
cd "$ROOT"
python3 "$KIT/plugin_tool.py" doctor
if [[ -n "${OP1_BFIN_TOOLCHAIN:-}" ]]; then
    GCC="$OP1_BFIN_TOOLCHAIN/bin/bfin-elf-gcc"
else
    GCC="$(PYTHONPATH="$KIT/tools/op1mod" python3 -c 'from build import tool,toolchain; print(tool(toolchain(),"gcc"))')"
    export OP1_BFIN_TOOLCHAIN="$(dirname "$(dirname "$GCC")")"
fi
# Optional separately built C++ frontend; keep the shared C SDK toolchain intact.
CXX="${HITSMD_BFIN_CXX:-$OP1_BFIN_TOOLCHAIN/bin/bfin-elf-g++}"
if [[ ! -x "$CXX" && -z "${HITSMD_BFIN_CXX:-}" ]]; then
    CXX="${OP1_BFIN_TOOLCHAIN}-cxx/bin/bfin-elf-g++"
fi
if [[ ! -x "$CXX" ]]; then
    echo "Missing bfin-elf-g++ (the plain OPUS C-only compiler cannot compile this C++ DSP)." >&2
    echo "Provide a BF524-capable Blackfin GCC toolchain built with --enable-languages=c,c++." >&2
    exit 2
fi
mkdir -p "$ROOT/build"
STAGE="$(mktemp -d "$ROOT/build/hitsmd-stage.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT
cp "$ROOT/opus/manifest.txt" "$STAGE/"
{ printf '#define HM_FREESTANDING 1\n'; cat "$ROOT/opus/hitsmd.c"; } > "$STAGE/hitsmd.c"
cp "$ROOT/../fluke-suite/grip-release/Hits/encoder_speed.h" "$ROOT/../fluke-suite/shared/drum_params.h" "$ROOT/../fluke-suite/shared/drum_provider.h" "$ROOT/../fluke-suite/grip-release/Hits/mod_link.h" "$ROOT/../fluke-suite/grip-release/Hits/grip_link.h" "$ROOT/opus/hitsmd_stems.h" "$ROOT/../fluke-suite/shared/hits_stems.h" "$ROOT/src/hitsmd_core.h" "$ROOT/../fluke-suite/grip-release/Hits/fluke_link.h" "$STAGE/"
# SDK packer only consumes C/assembly, compile the C++ DSP to genuine target assembly.
MUL_FLAG=
if [[ "${HITSMD_PORTABLE_MUL:-0}" == 1 ]]; then
    MUL_FLAG=-DHM_PORTABLE_BF524_MUL
fi
"$CXX" -mcpu=bf524-any -O2 -std=c++17 -ffreestanding -fno-builtin \
    -fno-common -fno-exceptions -fno-rtti -fno-threadsafe-statics \
    -fno-use-cxa-atexit -fno-unwind-tables -fno-asynchronous-unwind-tables \
    -DHM_FREESTANDING ${MUL_FLAG:+"$MUL_FLAG"} -Wall -Wextra -Werror \
    -I"$ROOT/src" -I"$ROOT/vendor/openxy" -I"$ROOT/vendor/mnmd" \
    -S "$ROOT/src/hitsmd_core.cpp" -o "$STAGE/core.s"
# Use the official packer, never a renamed object or an invented .opmod header.
python3 "$KIT/plugin_tool.py" build "$STAGE" --out "$STAGE/hitsmd.opmod"
python3 "$KIT/plugin_tool.py" show "$STAGE/hitsmd.opmod"
OUTPUT="${1:-$ROOT/build/hitsmd.opmod}"
if [[ -e "$OUTPUT" ]]; then
    echo "Output already exists: $OUTPUT" >&2
    exit 2
fi
mkdir -p "$(dirname "$OUTPUT")"
mv "$STAGE/hitsmd.opmod" "$OUTPUT"
printf 'Built and decoded: %s\n' "$OUTPUT"
