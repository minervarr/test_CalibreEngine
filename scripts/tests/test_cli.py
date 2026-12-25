"""Tests for the command line: it must not touch a toolchain to parse.

Run:  python3 -m pytest scripts/tests -q
"""

from __future__ import annotations

import pytest

from calibre_engine_build import cli


def test_version_prints_and_exits_zero(capsys: pytest.CaptureFixture[str]) -> None:
    assert cli.main(["--version"]) == 0
    assert "ce-build" in capsys.readouterr().out


def test_unknown_command_is_a_usage_error(capsys: pytest.CaptureFixture[str]) -> None:
    # argparse itself exits 2 for a command outside the choices.
    with pytest.raises(SystemExit) as excinfo:
        cli.main(["frobnicate"])
    assert excinfo.value.code == 2


def test_dry_run_build_runs_nothing(capsys: pytest.CaptureFixture[str]) -> None:
    # --dry-run needs no toolchain and must still print the cmake lines.
    assert cli.main(["build", "--dev", "--dry-run"]) == 0
    out = capsys.readouterr().out
    assert "cmake" in out
    assert "--preset dev" in out
    assert "cmake --build --preset dev" in out


def test_release_uses_the_release_preset(capsys: pytest.CaptureFixture[str]) -> None:
    assert cli.main(["build", "--release", "--dry-run"]) == 0
    out = capsys.readouterr().out
    assert "--preset release" in out
    assert "build/release/ce-convert" in out


def test_extra_cmake_argument_must_be_d() -> None:
    with pytest.raises(SystemExit) as excinfo:
        cli.main(["build", "--dry-run", "notadefine"])
    assert excinfo.value.code == 2


def test_dev_and_release_are_mutually_exclusive() -> None:
    with pytest.raises(SystemExit) as excinfo:
        cli.main(["build", "--dev", "--release"])
    assert excinfo.value.code == 2
