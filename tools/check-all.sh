#!/usr/bin/env bash
# Local release gate: release and sanitizer builds, CTest and the Python
# build-tool tests. Run this before tagging a release. No calibre or network
# access is required; the conformance corpus is recorded.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

src_flags=(-DCE_SRC_DIR="${CE_SRC_DIR:-$root/../src_CalibreEngine}")

echo "==> release build"
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCE_WARNINGS_AS_ERRORS=OFF "${src_flags[@]}"
cmake --build build/release

echo "==> release tests"
ctest --test-dir build/release --output-on-failure

echo "==> dev (ASan/UBSan) build"
cmake -S . -B build/dev -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined" -DCE_WARNINGS_AS_ERRORS=ON "${src_flags[@]}"
cmake --build build/dev

echo "==> dev tests"
ctest --test-dir build/dev --output-on-failure

echo "==> Python build-tool tests"
# The tests live here but exercise the build tool of src_CalibreEngine and
# look for a checkout from the current directory, so run them from there.
src_dir="${CE_SRC_DIR:-$root/../src_CalibreEngine}"
if command -v uv >/dev/null 2>&1; then
    # uv environment (pytest dev group) comes from src_CalibreEngine/scripts.
    (cd "$src_dir" && uv run --project scripts pytest "$root/scripts/tests" -q -p no:cacheprovider)
elif python3 -c 'import pytest' >/dev/null 2>&1; then
    (cd "$src_dir" && CE_SRC_DIR="$src_dir" python3 -m pytest "$root/scripts/tests" -q -p no:cacheprovider)
else
    echo "pytest is not installed; skipping the Python build-tool tests" >&2
fi

echo "check-all: OK"
