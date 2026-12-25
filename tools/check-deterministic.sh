#!/usr/bin/env bash
# Verify that repeated conversions produce byte-identical TXTZ output.
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "usage: $0 <ce-convert> <input.epub>" >&2
    exit 2
fi

binary=$1
input=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

"$binary" "$input" "$work/first.txtz" --deterministic >/dev/null
"$binary" "$input" "$work/second.txtz" --deterministic >/dev/null

if ! cmp -s "$work/first.txtz" "$work/second.txtz"; then
    echo "determinism: TXTZ output differs between runs" >&2
    exit 1
fi

echo "determinism: OK"
