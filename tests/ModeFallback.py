"""A missing optional atlas must not lock the Windows client out of classic mode."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

exe = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    install = root / "test/bin/game"
    install.mkdir(parents=True)
    shutil.copy2(exe, install)
    shutil.copytree(exe.parent / "resources", install / "resources",
                    ignore=shutil.ignore_patterns("ninslash.png"))
    profile = root / "profile"
    (profile / "Tee3D").mkdir(parents=True)
    (profile / "Tee3D/game-mode.txt").write_text("ninslash", encoding="ascii")
    subprocess.run([install / exe.name, "--smoke-fallback"], cwd=install,
                   env=dict(os.environ, LOCALAPPDATA=str(profile)), check=True, timeout=35)
