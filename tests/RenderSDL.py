"""Render the real menu and DM1 in an isolated desktop, without player settings."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops, ImageStat


def read_frame(path):
    with Image.open(path) as frame:
        if frame.size != (960, 540):
            raise ValueError(f"{path}: unexpected size {frame.size}")
        rgb = frame.convert("RGB")
    # Ignore edge HUD elements: clear-only frames with text must not pass.
    center = rgb.crop((120, 90, 840, 450))
    if max(ImageStat.Stat(center).stddev) < 15:
        raise ValueError(f"{path}: almost uniform playfield")
    return center


def verify(client, output):
    output.mkdir(parents=True, exist_ok=True)
    menu, arena = (output / name for name in ("menu.png", "arena.png"))
    for path in (menu, arena):
        path.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory() as home:
        env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=home, XDG_DATA_HOME=home)
        subprocess.run([client, "--smoke-test", output], cwd=home, env=env, check=True, timeout=75)
    delta = ImageChops.difference(read_frame(menu), read_frame(arena))
    if max(ImageStat.Stat(delta).mean) < 10:
        raise ValueError("Enter did not visibly switch from the menu to DM1")
    print("OpenGL menu and DM1 frames verified")


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
