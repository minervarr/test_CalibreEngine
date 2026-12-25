#!/usr/bin/env bash
# Build a profile-guided, LTO release ce-convert with GCC.
#
#   tools/pgo.sh
#   tools/pgo.sh --jobs 8
#
# The program is built from src_CalibreEngine (CE_SRC_DIR overrides the sibling default); build
# products go under this repository's build/.
# Training uses the bundled quick-start and synthetic corpus. The final binary
# is build/release-pgo/ce-convert. The normal release preset is untouched.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
src="${CE_SRC_DIR:-$root/../src_CalibreEngine}"   # program repository (src_CalibreEngine)
src="$(cd "$src" && pwd)"
jobs="$(nproc)"
while [[ $# -gt 0 ]]; do
    case "$1" in
        -j|--jobs)
            jobs="${2:?missing job count}"
            shift 2
            ;;
        -h|--help)
            sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "unknown option: $1" >&2
            exit 2
            ;;
    esac
done

cc="$(command -v gcc || true)"
cxx="$(command -v g++ || true)"
if [[ -z "$cc" || -z "$cxx" ]]; then
    echo "gcc and g++ are required for the PGO build" >&2
    exit 1
fi
compiler_version="$("$cxx" --version 2>/dev/null | head -1 || true)"
if [[ "$compiler_version" != *GCC* ]]; then
    echo "expected GCC, got: $compiler_version" >&2
    exit 1
fi

generate_dir="$root/build/pgo-generate"
profile_dir="$root/build/pgo-data"
final_dir="$root/build/release-pgo"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$profile_dir"
rm -rf "$profile_dir"/*
mkdir -p "$profile_dir"

shopt -s nullglob
books=("$root"/tests/corpus/quick_start/*.epub "$root"/tests/corpus/synthetic/*.epub)
shopt -u nullglob
if [[ ${#books[@]} -eq 0 ]]; then
    echo "no training books under tests/corpus" >&2
    exit 1
fi

fresh=()
if cmake --help 2>/dev/null | grep -q -- '--fresh'; then
    fresh=(--fresh)
fi

gen_flags="-O3 -DNDEBUG -fprofile-generate=$profile_dir"
use_flags="-O3 -DNDEBUG -flto=auto -fno-plt -fipa-pta -fprofile-use=$profile_dir -fprofile-correction -fprofile-partial-training -Wno-error=coverage-mismatch"

echo "== PGO compiler: $compiler_version"
echo "== Building instrumented ce-convert"
cmake "${fresh[@]}" -S "$src" -B "$generate_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$cc" \
    -DCMAKE_CXX_COMPILER="$cxx" \
    -DCE_WARNINGS_AS_ERRORS=OFF \
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF \
    -DCMAKE_C_FLAGS_RELEASE="$gen_flags" \
    -DCMAKE_CXX_FLAGS_RELEASE="$gen_flags" \
    -DCMAKE_EXE_LINKER_FLAGS="-fprofile-generate=$profile_dir"
cmake --build "$generate_dir" --target ce-convert --clean-first -j "$jobs"

echo "== Training on ${#books[@]} books"
for book in "${books[@]}"; do
    "$generate_dir/ce-convert" "$book" "$tmp/out.md" --keep-links --inline-toc >/dev/null 2>&1 || true
done

echo "== Building PGO+LTO ce-convert"
cmake "${fresh[@]}" -S "$src" -B "$final_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$cc" \
    -DCMAKE_CXX_COMPILER="$cxx" \
    -DCE_WARNINGS_AS_ERRORS=OFF \
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF \
    -DCMAKE_C_FLAGS_RELEASE="$use_flags" \
    -DCMAKE_CXX_FLAGS_RELEASE="$use_flags" \
    -DCMAKE_EXE_LINKER_FLAGS="-flto=auto -fprofile-use=$profile_dir"
cmake --build "$final_dir" --target ce-convert --clean-first -j "$jobs"

echo
echo "PGO binary: $final_dir/ce-convert"
