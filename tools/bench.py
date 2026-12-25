#!/usr/bin/env python3
"""Repeatable conversion benchmark with per-run peak RSS.

The shell bench script samples /proc while the child runs; that is noisy for
conversions that finish in tens of milliseconds. This script uses wait4(2) so
the kernel reports the exact peak RSS of each child.

Stdlib only. Linux/POSIX, matching the project's supported platform.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import statistics
import sys
import tempfile
import time
from dataclasses import dataclass, asdict
from pathlib import Path

FORMATS = ("txtz", "md", "txt")


@dataclass
class Run:
    seconds: float
    peak_rss_kib: int


@dataclass
class Result:
    book: str
    format: str
    runs: int
    warmup: int
    median_ms: float
    p95_ms: float
    min_ms: float
    max_ms: float
    peak_rss_kib: int
    output_bytes: int
    images: int


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("books", nargs="+", help="EPUB input files")
    parser.add_argument(
        "--binary",
        default="build/release/ce-convert",
        help="ce-convert binary (default: build/release/ce-convert)",
    )
    parser.add_argument("--format", choices=FORMATS, default="txtz", help="output format")
    parser.add_argument("--runs", type=int, default=7, help="measured runs (default: 7)")
    parser.add_argument("--warmup", type=int, default=2, help="warmup runs (default: 2)")
    parser.add_argument("--json", action="store_true", help="emit JSON instead of a table")
    parser.add_argument("--verbose", action="store_true", help="show child output")
    return parser.parse_args(argv)


def output_suffix(fmt: str) -> str:
    return {"txtz": ".txtz", "md": ".md", "txt": ".txt"}[fmt]


def conversion_args(binary: str, book: Path, output: Path, fmt: str) -> list[str]:
    args = [binary, str(book), str(output), "--txt-output-formatting=markdown"]
    if fmt != "txt":
        args.append("--keep-image-references")
    return args


def run_once(argv: list[str], verbose: bool) -> Run:
    start = time.perf_counter_ns()
    pid = os.fork()
    if pid == 0:  # child
        try:
            if not verbose:
                devnull = os.open(os.devnull, os.O_WRONLY)
                os.dup2(devnull, 1)
                os.dup2(devnull, 2)
            os.execv(argv[0], argv)
        finally:
            os._exit(127)

    _, status, usage = os.wait4(pid, 0)
    elapsed = (time.perf_counter_ns() - start) / 1_000_000_000
    if not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
        raise RuntimeError(f"conversion failed (status {status}): {' '.join(argv)}")
    return Run(seconds=elapsed, peak_rss_kib=usage.ru_maxrss)


def count_images(output: Path) -> int:
    if output.suffix == ".txtz":
        import zipfile

        with zipfile.ZipFile(output) as archive:
            return sum(1 for name in archive.namelist() if name.startswith("images/") and not name.endswith("/"))
    if output.suffix == ".md":
        directory = output.parent / (output.stem + "_images")
        if directory.is_dir():
            return sum(1 for path in directory.rglob("*") if path.is_file())
    return 0


def percentile(values: list[float], fraction: float) -> float:
    ordered = sorted(values)
    index = min(len(ordered) - 1, max(0, math.ceil(fraction * len(ordered)) - 1))
    return ordered[index]


def bench_book(binary: str, book: Path, fmt: str, runs: int, warmup: int, verbose: bool) -> Result:
    with tempfile.TemporaryDirectory(prefix="ce-bench-") as tmp:
        output = Path(tmp) / ("out" + output_suffix(fmt))
        argv = conversion_args(binary, book, output, fmt)
        for _ in range(warmup):
            run_once(argv, verbose)
        samples = [run_once(argv, verbose) for _ in range(runs)]
        output_bytes = output.stat().st_size if output.exists() else 0
        images = count_images(output)

    times = [sample.seconds * 1000.0 for sample in samples]
    return Result(
        book=str(book),
        format=fmt,
        runs=runs,
        warmup=warmup,
        median_ms=round(statistics.median(times), 3),
        p95_ms=round(percentile(times, 0.95), 3),
        min_ms=round(min(times), 3),
        max_ms=round(max(times), 3),
        peak_rss_kib=max(sample.peak_rss_kib for sample in samples),
        output_bytes=output_bytes,
        images=images,
    )


def print_table(results: list[Result]) -> None:
    print(f"{'book':44} {'fmt':4} {'median':>9} {'p95':>9} {'rss':>9} {'output':>10} {'images':>6}")
    for result in results:
        book = Path(result.book).name
        if len(book) > 44:
            book = "..." + book[-41:]
        print(
            f"{book:44} {result.format:4} {result.median_ms:8.1f}ms "
            f"{result.p95_ms:8.1f}ms {result.peak_rss_kib:7}KiB "
            f"{result.output_bytes:10} {result.images:6}"
        )


def main(argv: list[str]) -> int:
    args = parse_args(argv)
    if args.runs < 1:
        print("--runs must be at least 1", file=sys.stderr)
        return 2
    if args.warmup < 0:
        print("--warmup cannot be negative", file=sys.stderr)
        return 2

    binary = os.path.abspath(args.binary)
    if not os.access(binary, os.X_OK):
        print(f"not an executable: {binary}", file=sys.stderr)
        return 2

    results: list[Result] = []
    try:
        for name in args.books:
            book = Path(name)
            if not book.is_file():
                print(f"missing input: {book}", file=sys.stderr)
                return 2
            results.append(bench_book(binary, book, args.format, args.runs, args.warmup, args.verbose))
    except (OSError, RuntimeError) as error:
        print(error, file=sys.stderr)
        return 1

    if args.json:
        json.dump([asdict(result) for result in results], sys.stdout, indent=2)
        sys.stdout.write("\n")
    else:
        print_table(results)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
