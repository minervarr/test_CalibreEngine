#!/usr/bin/env bash
# Golden checks over the synthetic EPUB corpus. No calibre or network needed.
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <ce-convert>" >&2
    exit 2
fi

binary=$1
root="$(cd "$(dirname "$0")/.." && pwd)"
corpus="$root/tests/corpus/synthetic"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

check() {
    if ! grep -qF -- "$2" "$1"; then
        echo "missing marker in $(basename "$1"): $2" >&2
        exit 1
    fi
}

reject() {
    if grep -qF -- "$2" "$1"; then
        echo "unexpected marker in $(basename "$1"): $2" >&2
        exit 1
    fi
}

"$binary" "$corpus/semantics.epub" "$work/semantics.md" >/dev/null
check "$work/semantics.md" "See [^1] and [^2]."
check "$work/semantics.md" "[^1]: Remote note."
check "$work/semantics.md" "[^2]: Local note."
check "$work/semantics.md" "Term
: Definition"
check "$work/semantics.md" "| **A** | **B** |"
check "$work/semantics.md" "Figure caption."
check "$work/semantics.md" "<ruby>"
check "$work/semantics.md" "<math><mi>x</mi><mo>+</mo><mn>1</mn></math>"
check "$work/semantics.md" "Vector label"

"$binary" "$corpus/encoding.epub" "$work/encoding.md" >/dev/null
check "$work/encoding.md" "café — naïve"

"$binary" "$corpus/malformed.epub" "$work/malformed.md" >/dev/null
check "$work/malformed.md" "Before"
check "$work/malformed.md" "After"

"$binary" "$corpus/styles.epub" "$work/styles.md" >/dev/null
check "$work/styles.md" "*Media query text.*"
check "$work/styles.md" "Don't Stop-Me"
check "$work/styles.md" "shown"
reject "$work/styles.md" "secret"
check "$work/styles.md" "~~Struck text.~~"
check "$work/styles.md" "H<sup>2</sup>O"
check "$work/styles.md" "**Custom property weight.**"
check "$work/styles.md" "***Font shorthand.***"
check "$work/styles.md" "Line one with spaces"
check "$work/styles.md" "line two"
reject "$work/styles.md" "- Plain item"

"$binary" "$corpus/layout.epub" "$work/layout.md" >/dev/null
check "$work/layout.md" "# Learning Teaching"
check "$work/layout.md" "## The Essential Guide to English Language Teaching"
check "$work/layout.md" "# Chapter 1 Starting out"
check "$work/layout.md" "This is the first paragraph of the fixed layout page. It is wrapped over several visual lines that should reflow into one logical paragraph."
check "$work/layout.md" "## 1 Section one"
check "$work/layout.md" "### Task 1.1 Details"
check "$work/layout.md" "- First item continued"
check "$work/layout.md" "| Name | Count | Price |"
check "$work/layout.md" "| Alpha | 1 | 2.00 |"
check "$work/layout.md" "alpha, 1"
check "$work/layout.md" "pi, 16"

"$binary" "$corpus/formatting.epub" "$work/formatting.md" >/dev/null
check "$work/formatting.md" "# Formatting"
check "$work/formatting.md" "## Subtitle"
check "$work/formatting.md" "First paragraph with a link and *emphasis*."
check "$work/formatting.md" "- one"
check "$work/formatting.md" "    two"
check "$work/formatting.md" "> Quoted one."
check "$work/formatting.md" "> Quoted two."
check "$work/formatting.md" "| *a* | **b** |"
check "$work/formatting.md" "*Term*"
check "$work/formatting.md" ": **Definition**"
check "$work/formatting.md" "line one  "
check "$work/formatting.md" "  indented"
reject "$work/formatting.md" "&nbsp;"

echo "synthetic corpus: OK"
