"""Legacy text maps only (T3MAP 1). For DATA v4 use maptool.py inspect. Never changes the payload."""

import argparse
from pathlib import Path
import sys


def checksum(payload: bytes) -> bytes:
    value = 2166136261
    for byte in payload.replace(b"\r\n", b"\n"):
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return f"checksum {value:08x}".encode("ascii")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path, help="one .map file")
    parser.add_argument("--write", action="store_true", help="replace the second line in this file")
    args = parser.parse_args()
    path = args.file
    try:
        if path.suffix != ".map" or path.is_symlink() or not path.is_file():
            raise ValueError("expected a regular .map file")
        with path.open("rb") as source:
            data = source.read(65537)
        if len(data) > 65536:
            raise ValueError("map exceeds 64 KiB")
        if b"\0" in data or b"\r" in data.replace(b"\r\n", b"\n"):
            raise ValueError("expected LF or CRLF text")
        version, current, body = data.split(b"\n", 2)
        if version.removesuffix(b"\r") != b"T3MAP 1" or not current.startswith(b"checksum "):
            raise ValueError("expected T3MAP 1 and checksum header")
        header = checksum(body)
        print(header.decode("ascii"))
        if current.removesuffix(b"\r") == header:
            return 0
        if not args.write:
            print("checksum mismatch; file unchanged", file=sys.stderr)
            return 1
        ending = b"\r\n" if current.endswith(b"\r") else b"\n"
        result = version + b"\n" + header + ending + body
        if len(result) > 65536:
            raise ValueError("corrected map would exceed 64 KiB")
        path.write_bytes(result)
        return 0
    except (ValueError, OSError) as error:
        print(f"{path}: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
