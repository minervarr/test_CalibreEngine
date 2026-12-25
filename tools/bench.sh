#!/usr/bin/env bash
set -euo pipefail

binary="${1:-build/release/ce-convert}"
book="${2:?usage: tools/bench.sh [ce-convert] book.epub}"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

start="$(date +%s%N)"
"$binary" "$book" "$out/book.txtz" \
  --txt-output-formatting=markdown --keep-image-references >/dev/null &
pid=$!
max_rss=0
while kill -0 "$pid" 2>/dev/null; do
  rss="$(awk '/VmRSS/ {print $2}' "/proc/$pid/status" 2>/dev/null || true)"
  if [[ -n "$rss" && "$rss" -gt "$max_rss" ]]; then
    max_rss="$rss"
  fi
  sleep 0.01
done
wait "$pid"
end="$(date +%s%N)"

printf 'input:  %s\n' "$book"
printf 'output: %s bytes\n' "$(stat -c %s "$out/book.txtz")"
printf 'time:   %d ms\n' "$(( (end - start) / 1000000 ))"
printf 'rss:    %d KiB\n' "$max_rss"
printf 'images: %s\n' "$(unzip -l "$out/book.txtz" | awk '{print $4}' | grep -E '^images/[^/]' | wc -l)"
