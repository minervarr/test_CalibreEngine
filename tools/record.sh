#!/usr/bin/env bash
# Record calibre output for a conformance corpus case.
# Calibre is a development oracle, not a build or runtime dependency.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
calibre="${CALIBRE:-ebook-convert}"
out_root="${OUT:-$root/tests/corpus/expected}"

usage() {
  echo "usage: tools/record.sh [--calibre PATH] [--out DIR] book.epub ..." >&2
  exit 2
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --calibre)
      [ "$#" -ge 2 ] || usage
      calibre="$2"
      shift 2
      ;;
    --out)
      [ "$#" -ge 2 ] || usage
      out_root="$2"
      shift 2
      ;;
    -h|--help)
      usage
      ;;
    --)
      shift
      break
      ;;
    -*)
      echo "unknown option: $1" >&2
      usage
      ;;
    *)
      break
      ;;
  esac
done

if [ "$#" -eq 0 ]; then
  usage
fi

if ! command -v "$calibre" >/dev/null 2>&1; then
  echo "calibre's ebook-convert was not found; set CALIBRE or install calibre" >&2
  exit 2
fi

calibre_version="$("$calibre" --version 2>/dev/null | head -1 || echo unknown)"
args=(--txt-output-formatting=markdown --keep-image-references)

for book in "$@"; do
  if [ ! -f "$book" ]; then
    echo "not a file: $book" >&2
    exit 1
  fi

  case_name="$(basename "$book")"
  case_name="${case_name%.*}"
  case_name="${case_name// /_}"
  case_name="$(printf '%s' "$case_name" | tr -cd '[:alnum:]_.-')"
  if [ -z "$case_name" ]; then
    echo "cannot derive a case name from: $book" >&2
    exit 1
  fi

  work="$(mktemp -d)"
  trap 'rm -rf "$work"' EXIT

  "$calibre" "$book" "$work/calibre.txtz" "${args[@]}" >/dev/null 2>&1
  mkdir -p "$work/unpacked"
  unzip -q "$work/calibre.txtz" -d "$work/unpacked"

  dest="$out_root/$case_name"
  rm -rf "$dest"
  mkdir -p "$dest"

  cp "$work/unpacked/index.txt" "$dest/index.txt"
  sha256sum "$book" | awk '{print $1}' > "$dest/input.sha256"

  : > "$dest/images.sha256"
  if [ -d "$work/unpacked/images" ]; then
    (
      cd "$work/unpacked"
      find images -type f | sort | while IFS= read -r file; do
        sha256sum "$file"
      done | awk '{print $1}' | sort
    ) > "$dest/images.sha256"
  fi

  if command -v xmllint >/dev/null 2>&1; then
    if ! xmllint --c14n "$work/unpacked/metadata.opf" > "$dest/metadata.c14n.xml" 2>/dev/null; then
      cp "$work/unpacked/metadata.opf" "$dest/metadata.c14n.xml"
    fi
  else
    cp "$work/unpacked/metadata.opf" "$dest/metadata.c14n.xml"
  fi

  {
    echo "input: $book"
    echo "calibre: $calibre_version"
    echo "args: ${args[*]}"
  } > "$dest/case.txt"

  echo "recorded $case_name -> $dest"
  rm -rf "$work"
  trap - EXIT
done
