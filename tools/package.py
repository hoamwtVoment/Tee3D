"""Build one self-contained Tee3D directory per platform, never archive a live room."""
import argparse
from pathlib import Path
import subprocess
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def package(platform, build, output):
    win = platform == "windows"
    folder = "Tee3D-Win64" if win else "Tee3D-Linux-x64"
    archive = output / (folder + (".zip" if win else ".tar.gz"))
    output.mkdir(parents=True, exist_ok=True)
    files = {"server.cfg": ROOT / "server/server.cfg.example",
             "client.cfg.example": ROOT / "client/client.cfg.example",
             "README.txt": ROOT / "docs/quickstart.txt"}
    for program in ("tee3d", "tee3d-server", "tee3d-mapcheck", "tee3d-master"):
        name = program + (".exe" if win else "")
        files[name] = build / name
    if win:
        files["OpenSSL-LICENSE.txt"] = build / "OpenSSL-LICENSE.txt"
    else:
        files["tee3d-ninslash-server"] = build / "mods/ninslash/tee3d-ninslash-server"
        for name in ("server/tee3d.service", "mastersrv/tee3d-master.service",
                     "icons/tee3d-server.svg", "icons/tee3d-server.png", "icons/tee3d.png"):
            files[Path(name).name] = ROOT / name
    resources = subprocess.check_output(["git", "ls-files", "-z", "--", "resources"], cwd=ROOT)
    for name in resources.decode().split("\0"):
        if name:
            if name.lower().endswith((".pem", ".key", ".pfx", ".p12", ".sha256", ".cfg",
                                      "/tasks.md", "/agents.md")):
                raise ValueError(f"Private resource: {name}")
            files[name] = build / name
    for name, path in files.items():
        if not path.is_file() or path.is_symlink():
            raise ValueError(f"Missing or linked file: {name}")
    if win:
        with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as z:
            for name, path in sorted(files.items()):
                z.write(path, f"{folder}/{name}")
    else:
        with tarfile.open(archive, "w:gz", dereference=True) as tar:
            for name, path in sorted(files.items()):
                tar.add(path, arcname=f"{folder}/{name}", recursive=False)
    print(archive)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", choices=("windows", "linux"))
    parser.add_argument("build", type=Path)
    parser.add_argument("--output", type=Path, default=Path("."))
    args = parser.parse_args()
    package(args.platform, args.build, args.output)
