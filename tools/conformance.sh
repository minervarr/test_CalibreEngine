#!/usr/bin/env bash
# Compare ce-convert with the installed calibre on one or more EPUB files.
# Calibre is a development oracle, not a build or runtime dependency.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ours="${CE_CONVERT:-$root/build/release/ce-convert}"
calibre="${CALIBRE:-ebook-convert}"
strict=0
text_only=0
metadata=0
keep=0
recorded=0
expected_root="${EXPECTED:-$root/tests/corpus/expected}"

usage() {
  cat >&2 <<'EOF'
usage: tools/conformance.sh [options] book.epub ...

options:
  --strict       compare bytes, including trailing spaces and blank-line runs
  --text         compare visible text only; ignore blank lines, indentation and space runs
  --metadata     also compare canonicalized metadata.opf
  --recorded     compare against recorded outputs; do not invoke calibre
  --expected DIR recorded-output root (default: tests/corpus/expected)
  --keep         retain the work directory even on success
  --ours PATH    ce-convert binary (default: build/release/ce-convert)
  --calibre PATH ebook-convert binary (default: ebook-convert)
EOF
  exit 2
}

while [ "$#" -gt 0 ]; do
  case "$1" in
    --strict) strict=1; shift ;;
    --text) text_only=1; shift ;;
    --metadata) metadata=1; shift ;;
    --recorded) recorded=1; shift ;;
    --expected)
      [ "$#" -ge 2 ] || usage
      expected_root="$2"; shift 2
      ;;
    --keep) keep=1; shift ;;
    --ours)
      [ "$#" -ge 2 ] || usage
      ours="$2"; shift 2
      ;;
    --calibre)
      [ "$#" -ge 2 ] || usage
      calibre="$2"; shift 2
      ;;
    -h|--help) usage ;;
    --) shift; break ;;
    -*) echo "unknown option: $1" >&2; usage ;;
    *) break ;;
  esac
done

if [ "$#" -eq 0 ]; then
  usage
fi
if [ "$strict" -eq 1 ] && [ "$text_only" -eq 1 ]; then
  echo "--strict and --text are mutually exclusive" >&2
  usage
fi

if [ "$recorded" -eq 0 ] && ! command -v "$calibre" >/dev/null 2>&1; then
  echo "calibre's ebook-convert was not found; set CALIBRE, install calibre, or use --recorded" >&2
  exit 2
fi
if [ ! -x "$ours" ]; then
  echo "ce-convert was not found or is not executable: $ours" >&2
  exit 2
fi

work="$(mktemp -d)"
status=0

cleanup() {
  if [ "$status" -eq 0 ] && [ "$keep" -eq 0 ]; then
    rm -rf "$work"
  else
    echo "work dir: $work"
  fi
}
trap cleanup EXIT

normalize_text() {
  if [ "$strict" -eq 1 ]; then
    cat "$1"
  elif [ "$text_only" -eq 1 ]; then
    sed -e 's/[[:space:]]*$//' "$1" |
      grep -v '^[[:space:]]*$' |
      sed -e 's/^[[:space:]]*//' -e 's/[[:space:]][[:space:]]*/ /g' \
          -e 's/<[^>]*>//g' -e 's/[*_~`]//g' -e 's/[[:space:]][[:space:]]*/ /g'
  else
    sed 's/[[:space:]]*$//' "$1"
  fi
}

image_hashes() {
  local dir="$1"
  if [ ! -d "$dir/images" ]; then
    return 0
  fi
  (
    cd "$dir"
    find images -type f | sort | while IFS= read -r file; do
      sha256sum "$file"
    done | awk '{print $1}' | sort
  )
}

normalize_metadata() {
  local file="$1" filtered
  # Remove fields calibre always adds or that change per run. They are
  # documented output differences, not content differences.
  filtered="$(grep -v -E 'Contributor|timestamp|ms-chaptertour' "$file" || true)"
  if command -v xmllint >/dev/null 2>&1; then
    printf '%s\n' "$filtered" | xmllint --c14n - 2>/dev/null || printf '%s\n' "$filtered"
  else
    printf '%s\n' "$filtered"
  fi
}

case_name() {
  local name
  name="$(basename "$1")"
  name="${name%.*}"
  name="${name// /_}"
  printf '%s' "$name" | tr -cd '[:alnum:]_.-'
}

for book in "$@"; do
  if [ ! -f "$book" ]; then
    echo "not a file: $book" >&2
    status=1
    continue
  fi

  name="$(case_name "$book")"
  dir="$work/$name"
  mkdir -p "$dir/calibre" "$dir/ours"

  if [ "$recorded" -eq 1 ]; then
    expected="$expected_root/$name"
    if [ ! -f "$expected/index.txt" ]; then
      echo "MISSING RECORDED CASE: $name ($expected)" >&2
      status=1
      continue
    fi
    if ! "$ours" "$book" "$dir/ours/out.txtz" \
      --txt-output-formatting=markdown --keep-image-references \
      --markdown-compat=calibre >/dev/null 2>&1; then
      echo "CE-CONVERT FAILED: $book"
      status=1
      continue
    fi
    if ! unzip -q "$dir/ours/out.txtz" -d "$dir/ours/x"; then
      echo "UNZIP FAILED: $book"
      status=1
      continue
    fi

    normalize_text "$expected/index.txt" > "$dir/expected.txt"
    normalize_text "$dir/ours/x/index.txt" > "$dir/ours.txt"
    if diff -q "$dir/expected.txt" "$dir/ours.txt" >/dev/null; then
      echo "TEXT OK:   $book"
    else
      echo "TEXT DIFF: $book"
      diff -u "$dir/expected.txt" "$dir/ours.txt" | head -80 || true
      status=1
    fi

    image_hashes "$dir/ours/x" > "$dir/ours.images"
    if diff -q "$expected/images.sha256" "$dir/ours.images" >/dev/null; then
      echo "IMAGES OK: $book"
    else
      echo "IMAGES DIFF: $book"
      diff -u "$expected/images.sha256" "$dir/ours.images" | head -40 || true
      status=1
    fi

    if [ "$metadata" -eq 1 ]; then
      normalize_metadata "$expected/metadata.c14n.xml" > "$dir/expected.metadata.xml"
      normalize_metadata "$dir/ours/x/metadata.opf" > "$dir/ours.metadata.xml"
      if diff -q "$dir/expected.metadata.xml" "$dir/ours.metadata.xml" >/dev/null; then
        echo "METADATA OK: $book"
      else
        echo "METADATA DIFF: $book"
        diff -u "$dir/expected.metadata.xml" "$dir/ours.metadata.xml" | head -60 || true
        status=1
      fi
    fi
    continue
  fi

  if ! "$calibre" "$book" "$dir/calibre/out.txtz" \
    --txt-output-formatting=markdown --keep-image-references >/dev/null 2>&1; then
    echo "CALIBRE FAILED: $book"
    status=1
    continue
  fi
  if ! "$ours" "$book" "$dir/ours/out.txtz" \
    --txt-output-formatting=markdown --keep-image-references \
    --markdown-compat=calibre >/dev/null 2>&1; then
    echo "CE-CONVERT FAILED: $book"
    status=1
    continue
  fi

  if ! unzip -q "$dir/calibre/out.txtz" -d "$dir/calibre/x" ||
    ! unzip -q "$dir/ours/out.txtz" -d "$dir/ours/x"; then
    echo "UNZIP FAILED: $book"
    status=1
    continue
  fi

  normalize_text "$dir/calibre/x/index.txt" > "$dir/calibre.txt"
  normalize_text "$dir/ours/x/index.txt" > "$dir/ours.txt"

  if diff -q "$dir/calibre.txt" "$dir/ours.txt" >/dev/null; then
    echo "TEXT OK:   $book"
  else
    echo "TEXT DIFF: $book"
    diff -u "$dir/calibre.txt" "$dir/ours.txt" | head -80 || true
    status=1
  fi

  if diff -q <(image_hashes "$dir/calibre/x") <(image_hashes "$dir/ours/x") >/dev/null; then
    echo "IMAGES OK: $book"
  else
    echo "IMAGES DIFF: $book"
    diff -u <(image_hashes "$dir/calibre/x") <(image_hashes "$dir/ours/x") | head -40 || true
    status=1
  fi

  if [ "$metadata" -eq 1 ]; then
    normalize_metadata "$dir/calibre/x/metadata.opf" > "$dir/calibre.metadata.xml"
    normalize_metadata "$dir/ours/x/metadata.opf" > "$dir/ours.metadata.xml"
    if diff -q "$dir/calibre.metadata.xml" "$dir/ours.metadata.xml" >/dev/null; then
      echo "METADATA OK: $book"
    else
      echo "METADATA DIFF: $book"
      diff -u "$dir/calibre.metadata.xml" "$dir/ours.metadata.xml" | head -60 || true
      status=1
    fi
  fi
done

if [ "$status" -eq 0 ]; then
  echo "conformance: PASS"
else
  echo "conformance: FAIL"
fi
exit "$status"
