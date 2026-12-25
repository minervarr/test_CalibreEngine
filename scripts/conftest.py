"""pytest configuration: the build tool lives in the sibling repository src_CalibreEngine."""
import os
import sys
from pathlib import Path

_src = Path(os.environ.get("CE_SRC_DIR", Path(__file__).resolve().parents[2] / "src_CalibreEngine"))
sys.path.insert(0, str(_src / "scripts" / "src"))
