"""cmake configure + build through the repository presets.

The presets in ``CMakePresets.json`` own the build directories and sanitizer
flags; this module only spells out the command lines.
"""

from __future__ import annotations

from collections.abc import Mapping, Sequence
from pathlib import Path

from . import paths
from .process import run_checked
from .toolchain import Toolchain
from .ui import step


def configure_command(
    toolchain: Toolchain,
    preset_name: str,
    *,
    extra: Sequence[str] = (),
) -> list[str]:
    """The exact ``cmake`` configure line (preset + extra cache entries)."""
    return [toolchain.cmake, "--preset", preset_name, *(str(arg) for arg in extra)]


def build_command(toolchain: Toolchain, preset_name: str, jobs: int) -> list[str]:
    """``cmake --build`` for an already-configured preset."""
    return [toolchain.cmake, "--build", "--preset", preset_name, "-j", str(jobs)]


def configure(
    root: Path,
    build_dir: Path,
    *,
    toolchain: Toolchain,
    preset_name: str,
    extra: Sequence[str] = (),
    env: Mapping[str, str] | None = None,
    dry_run: bool = False,
    step_label: str = "[2/3]",
) -> None:
    """Run the configure step, echoing the command first."""
    where = paths.display(root, build_dir)
    step(f"{step_label} Configuring preset '{preset_name}' -> {where}")
    run_checked(
        configure_command(toolchain, preset_name, extra=extra),
        what="cmake configure",
        env=env,
        cwd=str(root),
        dry_run=dry_run,
    )


def compile(
    root: Path,
    build_dir: Path,
    *,
    toolchain: Toolchain,
    preset_name: str,
    jobs: int,
    env: Mapping[str, str] | None = None,
    dry_run: bool = False,
    step_label: str = "[3/3]",
) -> None:
    """Run the build step, echoing the command first."""
    step(f"{step_label} Building preset '{preset_name}' ({jobs} jobs)...")
    run_checked(
        build_command(toolchain, preset_name, jobs),
        what="cmake build",
        env=env,
        cwd=str(root),
        dry_run=dry_run,
    )


def build_variant(
    root: Path,
    build_dir: Path,
    *,
    toolchain: Toolchain,
    preset_name: str,
    jobs: int,
    extra: Sequence[str] = (),
    env: Mapping[str, str] | None = None,
    dry_run: bool = False,
) -> Path:
    """Configure and build one preset; return the executable path."""
    configure(
        root,
        build_dir,
        toolchain=toolchain,
        preset_name=preset_name,
        extra=extra,
        env=env,
        dry_run=dry_run,
    )
    compile(
        root,
        build_dir,
        toolchain=toolchain,
        preset_name=preset_name,
        jobs=jobs,
        env=env,
        dry_run=dry_run,
    )
    return paths.binary_path(build_dir)
