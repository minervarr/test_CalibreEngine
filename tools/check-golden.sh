#!/usr/bin/env bash
# Exact golden-output check for the synthetic corpus.
# No calibre or network needed; this is the structural gate that the
# marker-only check-synthetic.sh cannot provide.
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <ce-convert>" >&2
    exit 2
fi

binary=$1
root="$(cd "$(dirname "$0")/.." && pwd)"
corpus="$root/tests/corpus/synthetic"
golden="$root/tests/corpus/golden"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

status=0

check_case() {
    local case_name=$1
    mkdir -p "$work/$case_name"
    "$binary" "$corpus/$case_name.epub" "$work/$case_name/$case_name.md" >/dev/null

    if ! diff -u "$golden/$case_name.md" "$work/$case_name/$case_name.md"; then
        echo "golden mismatch: $case_name.md" >&2
        status=1
    fi

    "$binary" "$corpus/$case_name.epub" "$work/$case_name/$case_name.txt" >/dev/null
    if ! diff -u "$golden/$case_name.txt" "$work/$case_name/$case_name.txt"; then
        echo "golden mismatch: $case_name.txt" >&2
        status=1
    fi

    # Every image reference in the golden file must have a matching sidecar.
    local image_dir="$work/$case_name/${case_name}_images"
    if grep -qE "\(${case_name}_images/" "$golden/$case_name.md"; then
        if [ ! -d "$image_dir" ] || [ -z "$(ls -A "$image_dir")" ]; then
            echo "missing image sidecars for $case_name" >&2
            status=1
        fi
    fi
}

for case_name in semantics encoding malformed styles layout formatting; do
    check_case "$case_name"
done

if [ "$status" -ne 0 ]; then
    exit 1
fi
echo "golden corpus: OK"
