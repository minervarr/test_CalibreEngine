"""calibreEngine's build tool: a stdlib-only Python zipapp around cmake presets.

The runtime imports nothing outside the standard library, which is why it can be
shipped as a single ``.pyz`` and run by a stock interpreter. Python is a
development convenience only; the C++ build has no Python dependency.
"""

from __future__ import annotations
