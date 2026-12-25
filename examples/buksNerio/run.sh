#!/usr/bin/env bash
# Convert an EPUB from this folder and show the result.
#
#   ./run.sh                         pick a book interactively
#   ./run.sh path/to/book.epub       convert one book
#   ./run.sh path/to/book.epub --quiet
#
# Outputs go to out/<name>.txtz and out/<name>.md.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"
src="${CE_SRC_DIR:-$root/../src_CalibreEngine}"   # program repository (src_CalibreEngine)
binary="$root/build/release/ce-convert"
input=""
quiet=0

for arg in "$@"; do
    case "$arg" in
        -h|--help)
            sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        --quiet) quiet=1 ;;
        *) input="$arg" ;;
    esac
done

if [[ ! -x "$binary" ]]; then
  echo "== Building release binary"
  cmake -S "$src" -B "$root/build/release" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCE_WARNINGS_AS_ERRORS=OFF
  cmake --build "$root/build/release" --target ce-convert -j "$(nproc)"
fi

books=()
while IFS= read -r -d '' file; do
  books+=("$file")
done < <(find "$here" -maxdepth 1 -type f -iname '*.epub' -print0 | sort -z)

if [[ -z "$input" ]]; then
  if [[ ${#books[@]} -eq 0 ]]; then
    echo "No .epub files in $here" >&2
    echo "Copy a book here or pass a path: ./run.sh /path/to/book.epub" >&2
    exit 1
  fi
  if [[ ${#books[@]} -eq 1 ]]; then
    input="${books[0]}"
  elif [[ -t 0 ]]; then
    echo "Choose a book:"
    select choice in "${books[@]}"; do
      if [[ -n "${choice:-}" ]]; then
        input="$choice"
        break
      fi
      echo "Invalid choice." >&2
    done
  else
    echo "Multiple books found; pass one explicitly:" >&2
    printf '  %s\n' "${books[@]}" >&2
    exit 1
  fi
fi

if [[ ! -f "$input" ]]; then
  echo "No such file: $input" >&2
  exit 1
fi
input="$(cd "$(dirname "$input")" && pwd)/$(basename "$input")"
name="$(basename "$input" .epub)"
safe_name="${name// /_}"
outdir="$here/out"
mkdir -p "$outdir"

echo
echo "== Input"
echo "   $input"
debug_flag="-v"
if [[ "$quiet" -eq 0 ]]; then
  debug_flag="-vv"
fi
echo "== Converting to TXTZ (live progress)"
start="$(date +%s%N)"
"$binary" "$input" "$outdir/$safe_name.txtz" \
  --txt-output-formatting=markdown \
  --keep-image-references \
  --keep-links \
  --inline-toc \
  "$debug_flag"
mid="$(date +%s%N)"

echo "== Converting to Markdown bundle (live progress)"
"$binary" "$input" "$outdir/$safe_name.md" \
  --keep-links \
  --inline-toc \
  "$debug_flag"
end="$(date +%s%N)"

echo
echo "== Done"
printf '   TXTZ:     %s (%d ms)\n' "$outdir/$safe_name.txtz" "$(( (mid - start) / 1000000 ))"
printf '   Markdown: %s (%d ms)\n' "$outdir/$safe_name.md" "$(( (end - mid) / 1000000 ))"
printf '   Total:    %d ms\n' "$(( (end - start) / 1000000 ))"
printf '   Images:   %s\n' "$(find "$outdir/${safe_name}_images" -maxdepth 1 -type f 2>/dev/null | wc -l)"

if [[ "$quiet" -eq 1 ]]; then
  exit 0
fi

echo
echo "== TXTZ contents"
unzip -l "$outdir/$safe_name.txtz" | sed -n '1,20p'

echo
echo "== Markdown preview (first 100 lines)"
echo "   $outdir/$safe_name.md"
echo
sed -n '1,100p' "$outdir/$safe_name.md"

echo
echo "== Inspect"
echo "   unzip -p '$outdir/$safe_name.txtz' index.txt | less"
echo "   find '$outdir/${safe_name}_images' -type f"
