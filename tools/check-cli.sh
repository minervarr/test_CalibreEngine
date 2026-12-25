#!/usr/bin/env bash
# CLI behaviour checks that do not need calibre.
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "usage: $0 <ce-convert> <input.epub>" >&2
    exit 2
fi

binary=$(realpath "$1")
input=$(realpath "$2")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

fail() {
    echo "cli: $*" >&2
    exit 1
}

expect_failure() {
    local label=$1
    shift
    if "$@" >/dev/null 2>&1; then
        fail "$label should fail"
    fi
}

# Basic information exits.
"$binary" --help >"$work/help.txt" 2>&1 || fail "--help failed"
grep -q 'ce-convert input_file' "$work/help.txt" || fail "--help lacks usage"
"$binary" --version >"$work/version.txt" 2>&1 || fail "--version failed"
grep -q '^ce-convert ' "$work/version.txt" || fail "--version format changed"
if "$binary" >/dev/null 2>&1; then
    fail "no arguments should fail"
fi
expect_failure "unknown option" "$binary" "$input" "$work/x.txt" --no-such-option
expect_failure "missing option value" "$binary" "$input" "$work/x.txt" --title

# Input and output extension handling.
cp "$input" "$work/book.pdf"
expect_failure "unsupported input extension" "$binary" "$work/book.pdf" "$work/out.txt"
expect_failure "unsupported output extension" "$binary" "$input" "$work/out.xyz"
expect_failure "missing input file" "$binary" "$work/missing.epub" "$work/out.txt"

# .EXT shorthand uses the input stem in the current directory.
(cd "$work" && "$binary" "$input" ".md" >/dev/null)
stem=$(basename "$input" .epub)
[ -f "$work/$stem.md" ] || fail ".md shorthand did not create $stem.md"

# .md defaults to Markdown with image references; plain must be explicit.
"$binary" "$input" "$work/default.md" >/dev/null
grep -q '^# ' "$work/default.md" || fail ".md is not Markdown by default"
"$binary" "$input" "$work/plain.md" --txt-output-formatting=plain >/dev/null
if grep -q '^# ' "$work/plain.md"; then
    fail "--txt-output-formatting=plain emitted Markdown headings"
fi

image_input="$(cd "$(dirname "$0")/.." && pwd)/tests/corpus/synthetic/semantics.epub"
[ -f "$image_input" ] || fail "synthetic image input is missing"
"$binary" "$image_input" "$work/images.md" >/dev/null
grep -q '(images_images/' "$work/images.md" || fail ".md does not keep image references by default"

# Front matter.
"$binary" "$input" "$work/front.md" --markdown-front-matter --keep-image-references >/dev/null
[[ "$(head -n 1 "$work/front.md")" == "---" ]] || fail "front matter missing"
grep -q '^title: ' "$work/front.md" || fail "front matter title missing"
grep -q '^authors:' "$work/front.md" || fail "front matter authors missing"

# Inline TOC.
"$binary" "$input" "$work/toc.md" --inline-toc >/dev/null
grep -q 'Table of Contents' "$work/toc.md" || fail "--inline-toc produced no TOC"

# Extra and filtered CSS.
printf 'body { text-transform: uppercase }\n' >"$work/extra.css"
"$binary" "$input" "$work/extra.md" --extra-css="$work/extra.css" >/dev/null
grep -q 'CALIBRE QUICK START GUIDE' "$work/extra.md" || fail "--extra-css did not apply"
"$binary" "$input" "$work/filtered.md" --filter-css=text-transform >/dev/null
if grep -q 'CALIBRE QUICK START GUIDE' "$work/filtered.md"; then
    fail "--filter-css did not suppress text-transform"
fi
expect_failure "missing --extra-css file" "$binary" "$input" "$work/x.md" --extra-css="$work/nope.css"

# Image directory.
"$binary" "$image_input" "$work/image.md" --image-dir=assets >/dev/null
grep -q '(assets/' "$work/image.md" || fail "--image-dir was not used"
[ -d "$work/assets" ] || fail "--image-dir directory was not created"

# Newlines and encodings.
"$binary" "$input" "$work/crlf.txt" --newline=windows >/dev/null
if ! grep -q $'\r' "$work/crlf.txt"; then
    fail "--newline=windows produced no CR bytes"
fi
expect_failure "unsupported output encoding" "$binary" "$input" "$work/latin.txt" --txt-output-encoding=latin-1

# Metadata overrides land in the TXTZ metadata.
"$binary" "$input" "$work/meta.txtz" --title="Override Title" --authors="A, B" --language=de --publisher=P \
    --pubdate=2020 --series=S --series-index=2 >/dev/null
unzip -p "$work/meta.txtz" metadata.opf >"$work/metadata.opf"
grep -q '<dc:Title>Override Title</dc:Title>' "$work/metadata.opf" || fail "title override missing"
[ "$(grep -c '<dc:Creator' "$work/metadata.opf")" -eq 2 ] || fail "authors override missing"
grep -q '<dc:Language>de</dc:Language>' "$work/metadata.opf" || fail "language override missing"
grep -q '<dc:Publisher>P</dc:Publisher>' "$work/metadata.opf" || fail "publisher override missing"
grep -q '<dc:Date>2020</dc:Date>' "$work/metadata.opf" || fail "pubdate override missing"
grep -q 'name="calibre:series" content="S"' "$work/metadata.opf" || fail "series override missing"
grep -q 'name="calibre:series_index" content="2"' "$work/metadata.opf" || fail "series index override missing"

# Option validation and warnings.
expect_failure "negative max-line-length" "$binary" "$input" "$work/x.txt" --max-line-length=-1
"$binary" "$input" "$work/warn.txt" --force-max-line-length >"$work/warn.err" 2>&1
grep -q 'force-max-line-length' "$work/warn.err" || fail "--force-max-line-length warning missing"
"$binary" "$input" "$work/wrapped.txt" --max-line-length=40 >/dev/null
if awk 'length($0) > 40 { found = 1 } END { exit found ? 0 : 1 }' "$work/wrapped.txt"; then
    fail "wrapped output contains a line longer than 40 characters"
fi

# Rejected but acknowledged options.
expect_failure "textile" "$binary" "$input" "$work/bad.txt" --txt-output-formatting=textile
expect_failure "--smarten-punctuation" "$binary" "$input" "$work/bad.txt" --smarten-punctuation
expect_failure "--search-replace" "$binary" "$input" "$work/bad.txt" --search-replace='a,b'
expect_failure "--remove-paragraph-spacing" "$binary" "$input" "$work/bad.txt" --remove-paragraph-spacing
expect_failure "--insert-blank-line" "$binary" "$input" "$work/bad.txt" --insert-blank-line

# Debug pipeline writes a dump tree.
"$binary" "$input" "$work/debug.txt" --debug-pipeline="$work/dump" >/dev/null
[ -d "$work/dump" ] || fail "--debug-pipeline did not create its directory"
[ -n "$(find "$work/dump" -type f -print -quit)" ] || fail "--debug-pipeline wrote no files"

# Escaping manifest hrefs must not write outside the debug directory.
paths_input="$(cd "$(dirname "$0")/.." && pwd)/tests/corpus/synthetic/paths.epub"
[ -f "$paths_input" ] || fail "synthetic paths input is missing"
"$binary" "$paths_input" "$work/paths.txt" --debug-pipeline="$work/paths-dump" >/dev/null
[ -d "$work/paths-dump" ] || fail "--debug-pipeline did not create its directory for paths.epub"
if [ -e "$work/escape.xhtml" ]; then
    fail "debug pipeline wrote outside its target directory"
fi

echo "cli: OK"
