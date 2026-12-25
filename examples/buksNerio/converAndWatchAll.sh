#!/usr/bin/env bash
# Watch this folder and convert every new or modified EPUB automatically.
#
#   ./watch.sh
#
# Existing books are converted once at startup, then the folder is polled
# every second. Stop with Ctrl-C.
set -uo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
outdir="$here/out"
logdir="$outdir/logs"
mkdir -p "$logdir"
declare -A seen=()

scan() {
  while IFS= read -r -d '' file; do
    [[ -f "$file" ]] || continue
    local stamp
    stamp="$(stat -c '%Y:%s' "$file")"
    if [[ "${seen[$file]:-}" == "$stamp" ]]; then
      continue
    fi

    # Wait for the file size to settle so a half-copied EPUB is not parsed.
    local size1 size2
    size1="$(stat -c '%s' "$file")"
    sleep 1
    size2="$(stat -c '%s' "$file")"
    if [[ "$size1" != "$size2" ]]; then
      continue
    fi
    seen["$file"]="$stamp"

    local name safe log
    name="$(basename "$file" .epub)"
    safe="${name// /_}"
    log="$logdir/$safe.log"
    echo
    echo "======================================================================"
    echo "== $(date '+%H:%M:%S') converting $name"
    echo "======================================================================"
    if "$here/run.sh" "$file" --quiet 2>&1 | tee "$log"; then
      echo "== OK: $safe"
    else
      echo "== FAILED: $safe (see $log)" >&2
    fi
  done < <(find "$here" -maxdepth 1 -type f -iname '*.epub' -print0 | sort -z)
}

trap 'echo; echo "Stopped watching $here"; exit 0' INT TERM
echo "Watching $here"
echo "Drop .epub files here. Outputs land in $outdir. Press Ctrl-C to stop."
echo

while true; do
  scan
  sleep 1
done
