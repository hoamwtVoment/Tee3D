"""Verify a platform bundle before optionally exercising an isolated, fresh install."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]


def expected_files(target, build):
    win = target == "windows"
    folder = "Tee3D-Win64/" if win else "Tee3D-Linux-x64/"
    programs = {name + (".exe" if win else "") for name in
                ("tee3d", "tee3d-server", "tee3d-master", "tee3d-mapcheck")}
    expected = {"server.cfg": ROOT / "server/server.cfg.example",
                "client.cfg.example": ROOT / "client/client.cfg.example",
                "README.txt": ROOT / "docs/quickstart.txt"}
    if win:
        expected["OpenSSL-LICENSE.txt"] = build / "OpenSSL-LICENSE.txt"
    else:
        for name in ("server/tee3d.service", "mastersrv/tee3d-master.service",
                     "icons/tee3d-server.svg", "icons/tee3d-server.png", "icons/tee3d.png"):
            expected[Path(name).name] = ROOT / name
    tracked = subprocess.check_output(["git", "ls-files", "-z", "--", "resources"], cwd=ROOT)
    expected.update({name: ROOT / name for name in tracked.decode().split("\0") if name})
    expected.update({name: build / name for name in programs})
    if not win:
        programs.add("tee3d-ninslash-server")
        expected["tee3d-ninslash-server"] = build / "mods/ninslash/tee3d-ninslash-server"
    return {folder + name: path for name, path in expected.items()}, {folder + name for name in programs}


def verify(target, archive, build):
    expected, programs = expected_files(target, build)

    def check(name, size, content):
        if name.lower().endswith((".pem", ".key", ".pfx", ".p12", ".sha256", "/tasks.md", "/agents.md")):
            raise ValueError(f"private file in package: {name}")
        path = expected.pop(name, None)
        if path is None:
            raise ValueError(f"unexpected or duplicate file: {name}")
        if not size or size != path.stat().st_size or content() != path.read_bytes():
            raise ValueError(f"empty, stale or damaged file: {name}")

    if target == "windows":
        with zipfile.ZipFile(archive) as z:
            for member in z.infolist():
                if member.is_dir() or (member.external_attr >> 16) & 0o170000 == 0o120000:
                    raise ValueError(f"non-regular file: {member.filename}")
                check(member.filename, member.file_size, lambda: z.read(member))
    else:
        with tarfile.open(archive, "r:gz") as tar:
            for member in tar:
                if not member.isfile():
                    raise ValueError(f"non-regular file: {member.name}")
                if member.name in programs and not member.mode & 0o111:
                    raise ValueError(f"not executable: {member.name}")
                check(member.name, member.size, lambda: tar.extractfile(member).read())
    if expected:
        raise ValueError("missing: " + ", ".join(sorted(expected)))
    print(f"{archive}: all {target} binaries, bundled maps and resources verified")


def smoke(target, archive, build):
    from FirstRun import check
    win = target == "windows"
    suffix = ".exe" if win else ""
    with tempfile.TemporaryDirectory() as tmp:
        shutil.unpack_archive(archive, tmp)
        folder = Path(tmp) / ("Tee3D-Win64" if win else "Tee3D-Linux-x64")
        check(folder / ("tee3d-server" + suffix), build.resolve() / ("first_join" + suffix),
              folder / "server.cfg", install=folder)
        if not win:
            subprocess.run([sys.executable, "-B", ROOT / "mods/ninslash/tests/FirstRun.py",
                            folder / "tee3d-ninslash-server"], check=True, timeout=25)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=("windows", "linux"))
    parser.add_argument("archive", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("--smoke", action="store_true")
    args = parser.parse_args()
    try:
        verify(args.target, args.archive, args.build)
        if args.smoke:
            smoke(args.target, args.archive, args.build)
    except (OSError, ValueError, zipfile.BadZipFile, tarfile.TarError) as error:
        parser.error(str(error))
