#!/usr/bin/env bash
# Parse generated Markdown with pandoc or cmark when available.
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "usage: $0 <ce-convert> <input.epub>" >&2
    exit 2
fi

binary=$1
input=$2
parser=""
if command -v pandoc >/dev/null 2>&1; then
    parser="pandoc"
elif command -v cmark-gfm >/dev/null 2>&1; then
    parser="cmark-gfm"
elif command -v cmark >/dev/null 2>&1; then
    parser="cmark"
else
    echo "validate-markdown: no Markdown parser installed; skipping"
    exit 77
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

"$binary" "$input" "$work/book.md" --keep-image-references >/dev/null

case "$parser" in
    pandoc) "$parser" -f gfm -t html "$work/book.md" >/dev/null ;;
    *) "$parser" "$work/book.md" >/dev/null ;;
esac

echo "validate-markdown: OK ($parser)"
