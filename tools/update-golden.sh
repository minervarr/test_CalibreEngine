#!/usr/bin/env bash
# Regenerate the synthetic golden outputs. Run this only after an intentional
# renderer change; review the diff before committing.
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <ce-convert>" >&2
    exit 2
fi

binary=$1
root="$(cd "$(dirname "$0")/.." && pwd)"
corpus="$root/tests/corpus/synthetic"
golden="$root/tests/corpus/golden"
mkdir -p "$golden"

version=$("$binary" --version 2>/dev/null | head -1 || echo unknown)

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

for case_name in semantics encoding malformed styles layout formatting; do
    "$binary" "$corpus/$case_name.epub" "$work/$case_name.md" >/dev/null
    "$binary" "$corpus/$case_name.epub" "$work/$case_name.txt" >/dev/null
    cp "$work/$case_name.md" "$golden/$case_name.md"
    cp "$work/$case_name.txt" "$golden/$case_name.txt"
    {
        echo "input: tests/corpus/synthetic/$case_name.epub"
        echo "input.sha256: $(sha256sum "$corpus/$case_name.epub" | cut -d' ' -f1)"
        echo "command: ce-convert $case_name.epub $case_name.md"
        echo "command: ce-convert $case_name.epub $case_name.txt"
        echo "ce-convert: $version"
    } >"$golden/$case_name.provenance"
done

echo "golden corpus regenerated in $golden"
