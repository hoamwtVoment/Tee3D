"""Verify a CI archive against this checkout and its build, without extracting it."""
import argparse
from pathlib import Path
import subprocess
import tarfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]


def expected_files(target, build):
    if target in ("client", "linux-client"):
        directory = "resources"
        programs = ("tee3d.exe", "tee3d-mapcheck.exe") if target == "client" else ("tee3d", "tee3d-mapcheck")
        extras = ("client/client.cfg.example",)
    elif target == "windows-server":
        directory = "resources/maps"
        programs = ("tee3d-server.exe", "tee3d-master.exe", "tee3d-mapcheck.exe")
        extras = ("server/server.cfg.example",)
    else:
        directory = "resources/maps"
        programs = ("tee3d-server", "tee3d-master", "tee3d-mapcheck")
        extras = ("server/tee3d.service", "mastersrv/tee3d-master.service", "server/server.cfg.example",
                  "icons/tee3d-server.svg", "icons/tee3d-server.png")
    tracked = subprocess.check_output(["git", "ls-files", "-z", "--", directory], cwd=ROOT)
    expected = {name: ROOT / name for name in tracked.decode().split("\0") if name}
    expected.update({Path(name).name: ROOT / name for name in extras})
    expected.update({name: build / name for name in programs})
    if target == "windows-server":
        expected["OpenSSL-LICENSE.txt"] = build / "OpenSSL-LICENSE.txt"
    return expected, programs


def verify(target, archive, build):
    expected, programs = expected_files(target, build)

    def check(name, size, content):
        name = name.replace("\\", "/")
        path = expected.pop(name, None)
        if path is None:
            raise ValueError(f"unexpected or duplicate file: {name}")
        if not size or size != path.stat().st_size or content() != path.read_bytes():
            raise ValueError(f"empty, stale or damaged file: {name}")

    if target in ("client", "windows-server"):
        with zipfile.ZipFile(archive) as z:
            for member in z.infolist():
                if not member.is_dir():
                    check(member.filename, member.file_size, lambda: z.read(member))
    else:
        with tarfile.open(archive, "r:gz") as tar:
            for member in tar:
                if member.isdir():
                    continue
                if not member.isfile():
                    raise ValueError(f"non-regular file: {member.name}")
                if member.name in programs and not member.mode & 0o111:
                    raise ValueError(f"not executable: {member.name}")
                check(member.name, member.size, lambda: tar.extractfile(member).read())
    if expected:
        raise ValueError("missing: " + ", ".join(sorted(expected)))
    print(f"{archive}: all {target} binaries, bundled maps and resources verified")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=("client", "linux-client", "server", "windows-server"))
    parser.add_argument("archive", type=Path)
    parser.add_argument("build", type=Path)
    args = parser.parse_args()
    try:
        verify(args.target, args.archive, args.build)
    except (OSError, ValueError, zipfile.BadZipFile, tarfile.TarError) as error:
        parser.error(str(error))
