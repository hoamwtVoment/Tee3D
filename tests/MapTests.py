"""Cross-check authoring, DATA byte layout and the real shared game loader."""
import copy
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
import maptool as tool

checker = Path(sys.argv[1]).resolve()


def check(path, reason=""):
    p = subprocess.run([checker, path], capture_output=True, timeout=10)
    if reason:
        if p.returncode != 1 or reason.encode() not in p.stderr:
            raise RuntimeError(f"Expected {reason}, got {p.returncode}, {p.stderr!r}")
    elif p.returncode:
        raise RuntimeError(p.stderr)
    return p.stdout


def mutate(data, offset, word):
    result = bytearray(data)
    struct.pack_into("<I", result, offset, word)
    field = 72 + 4 * struct.unpack_from("<I", data, 20)[0] + 16
    struct.pack_into("<I", result, field, 0)
    struct.pack_into("<I", result, field, tool.checksum(result))
    return result


with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / "repacked.map"
    for name in ("baseplate", "dm1", "courtyard"):
        fixture = root / "tests/fixtures/maps"
        src = (fixture if name == "courtyard" else root / "maps") / (name+".json")
        original = (fixture if name == "courtyard" else root / "resources/maps") / (name+".map")
        data = original.read_bytes()
        doc = json.loads(src.read_text(encoding="utf8"))
        if data != tool.pack(doc) or data != tool.pack(json.loads(tool.project_text(tool.unpack(data)))):
            raise RuntimeError(f"{name}: map/project mismatch")
        print(check(original).decode().strip())

    # A creator can split the terrain into additional groups without changing
    # the simulated map. No decoder or map-specific registration is needed.
    edit = copy.deepcopy(doc)
    boxes = next(layer for layer in edit["layers"] if layer["type"] == "BOX3")
    edit["groups"].append({"id": 12, "name": "Platforms"})
    edit["layers"].append({"type": "BOX3", "group": 12, "id": 20, "records": boxes["records"][1:]})
    boxes["records"] = boxes["records"][:1]
    path.write_bytes(tool.pack(edit))
    if b"solids=7" not in check(path):
        raise RuntimeError("split terrain not loaded")

    oversized = copy.deepcopy(edit)
    oversized["layers"][-1]["records"] *= 12
    try:
        tool.pack(oversized)
    except ValueError as error:
        if "too many BOX3" not in str(error):
            raise
    else:
        raise RuntimeError("layer split bypassed budget")

    # A newer editor's non-gameplay layer must survive an older tool round trip.
    edit["layers"].append({"type": "TEST", "group": 12, "id": 25, "version": 7,
                           "optional": True, "hex": "01020304", "count": 1})
    extended = tool.pack(edit)
    path.write_bytes(extended)
    check(path)
    if tool.pack(tool.unpack(extended)) != extended:
        raise RuntimeError("lost optional layer")
    path.write_bytes(mutate(extended, extended.index(b"TEST")+8, 0))
    check(path, "unknown required layer")

    # Corrupt structural fields with a fresh checksum to reach the actual decoder.
    box = data.index(b"BOX3")
    base = 72 + 4 * struct.unpack_from("<I", data, 20)[0]
    for offset, word, error in (
            (16, 0xffffffff, "counts"), (20, 0xffffffff, "counts"),
            (40, 1, "type range"), (72, 4, "item offset"),
            (base+4, 0xfffffffc, "key or length"), (base+12, 99, "map info"),
            (box-4, 65535, "missing group"), (box+4, 2, "version"),
            (box+12, 0xffffffff, "length"), (box+16, 0x7fc00000, "record"),
            (box+16, 0x7f800000, "record")):
        path.write_bytes(mutate(data, offset, word))
        check(path, error)
    path.write_bytes(data[:-1])
    check(path, "header")
    path.write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
    check(path, "checksum")
    bad = copy.deepcopy(doc)
    next(layer for layer in bad["layers"] if layer["type"] == "SPAW")["records"][0]["position"][1] = 19
    path.write_bytes(tool.pack(bad))
    check(path, "unsupported")
    print("DATA directory, layer budgets, required/optional extensions and geometry passed")
