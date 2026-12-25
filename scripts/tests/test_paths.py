"""Tests for the build tool's pure parts (paths), which need no toolchain.

Run:  python3 -m pytest scripts/tests -q
"""

from __future__ import annotations

import os
from pathlib import Path

from calibre_engine_build import paths

# The build tool lives in src_CalibreEngine (sibling repository; CE_SRC_DIR overrides).
_SRC_MARKER = (
    Path(os.environ.get("CE_SRC_DIR", Path(__file__).resolve().parents[3] / "src_CalibreEngine"))
    / "scripts" / "tests" / "x.py"
)


def test_build_dir_naming() -> None:
    root = Path("/repo")
    assert paths.build_dir(root, debug=True) == root / "build/dev"
    assert paths.build_dir(root, debug=False) == root / "build/release"


def test_preset_names() -> None:
    assert paths.preset(debug=True) == "dev"
    assert paths.preset(debug=False) == "release"


def test_binary_path_is_under_the_build_dir() -> None:
    assert paths.binary_path(Path("/repo/build/dev")) == Path("/repo/build/dev/ce-convert")


def test_find_repo_root_from_this_file() -> None:
    # This file lives at <root>/scripts/tests/, so walking up must land on the
    # directory holding CMakeLists.txt + manifest.json.
    root = paths.find_repo_root(_SRC_MARKER)
    assert (root / "CMakeLists.txt").is_file()
    assert (root / "manifest.json").is_file()


def test_version_comes_from_manifest() -> None:
    root = paths.find_repo_root(_SRC_MARKER)
    assert paths.version(root) == paths.load_manifest(root)["version"]


def test_display_shortens_paths_under_root() -> None:
    root = Path("/repo")
    assert paths.display(root, Path("/repo/build/dev")) == "build/dev"
    assert paths.display(root, Path("/elsewhere/x")) == "/elsewhere/x"
