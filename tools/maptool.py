"""Build or unpack Tee3D DATA v4 maps. Python 3.9+, no external packages."""
import argparse
import json
import math
import os
import re
import struct
import tempfile
from pathlib import Path

INFO, GROUP, LAYER = 0x3300, 0x3301, 0x3302
WEAPONS = ("hammer", "gun", "shotgun", "grenade", "laser", "ninja")
PICKUPS = ("weapon", "health", "armor")
DECOR = ("tree", "fence", "shrub")
AXES = ("none", "X", "-X", "Z", "-Z")
# The authoring schema is also the inverse codec. Never serialize native structs.
SCHEMAS = {
    "SPAW": (("position", "3f"), ("yaw", "f"), ("pitch", "f")),
    "LAND": (("xz", "2f"),),
    "BOX3": (("min", "3f"), ("max", "3f")),
    "BOTS": (("position", "3f"), ("color", "I"), ("weapon", WEAPONS), ("yaw", "f")),
    "PICK": (("position", "3f"), ("weapon", WEAPONS), ("kind", PICKUPS)),
    "DECO": (("position", "3f"), ("kind", DECOR), ("axis", AXES), ("scale", "f")),
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def label(value, size):
    raw = value.encode("utf8")
    require(0 < len(raw) <= size and b"\0" not in raw, f"bad label: {value!r}")
    return raw


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def codec(tag):
    return struct.Struct("<" + "".join("I" if isinstance(fmt, tuple) else fmt
                                       for _, fmt in SCHEMAS[tag]))


def encode(tag, row):
    values = []
    require(set(row) == {k for k, _ in SCHEMAS[tag]}, f"invalid {tag} fields: {row}")
    for key, fmt in SCHEMAS[tag]:
        v = row[key]
        if isinstance(fmt, tuple):
            values.append(fmt.index(v))
        elif len(fmt) == 2:
            require(len(v) == int(fmt[0]), f"bad {key} length")
            values.extend(v)
        else:
            values.append(v)
    require(all(type(n) in (int, float) and math.isfinite(n) for n in values), "invalid number")
    return codec(tag).pack(*values)


def decode(tag, values):
    row = {}
    fields = iter(values)
    for key, fmt in SCHEMAS[tag]:
        if isinstance(fmt, tuple):
            row[key] = fmt[next(fields)]
        elif len(fmt) == 2:
            row[key] = [next(fields) for _ in range(int(fmt[0]))]
        else:
            row[key] = next(fields)
    return row


def pack(doc):
    require(set(doc) == {"format", "name", "id", "bounds", "groups", "layers"} and
            doc["format"] == "T3DM/1", "expected T3DM/1 project")
    require(re.fullmatch(r"[a-zA-Z0-9_.-]{1,12}", doc["name"]) and
            re.search("[a-zA-Z]", doc["name"]) and 0 <= doc["id"] <= 255, "invalid name or id")
    require(all(1 <= v <= 198 for v in doc["bounds"]), "invalid bounds")
    meta = struct.pack("<4sIIIff12s", b"T3DM", 1, 0, doc["id"], *doc["bounds"], label(doc["name"], 12))
    groups, layers = {}, {}
    counts = dict.fromkeys(SCHEMAS, 0)
    for g in doc["groups"]:
        i = g["id"]
        require(set(g) == {"id", "name"} and 0 <= i <= 65535 and i not in groups, "invalid group")
        groups[i] = struct.pack("<I16s", 1, label(g["name"], 16))
    for layer in doc["layers"]:
        i, group, tag = layer["id"], layer["group"], layer["type"]
        require(group in groups and 0 <= i <= 65535 and i not in layers, "invalid group or layer id")
        require(len(tag.encode("ascii")) == 4, "layer tag must be four ASCII bytes")
        version = layer.get("version", 1)
        optional = layer.get("optional", False)
        require(type(optional) is bool, "optional must be true or false")
        if tag in SCHEMAS:
            require(version == 1, f"unsupported {tag} version")
            records = layer["records"]
            count = len(records)
            counts[tag] += count
            data = b"".join(encode(tag, row) for row in records)
            fields = {"records"}
        else:
            require(optional, f"unknown required layer {tag}")
            data, count = bytes.fromhex(layer["hex"]), layer["count"]
            require(len(data) % 4 == 0, "unaligned extension layer")
            fields = {"hex", "count"}
        require(set(layer) - fields <= {"id", "group", "type", "version", "optional"}, "invalid layer fields")
        layers[i] = struct.pack("<I4sIII", group, tag.encode("ascii"), version, optional, count) + data
    require(counts["SPAW"] == 1 and counts["LAND"] == 7, "expected spawn and seven landings")
    for tag, limit in (("BOX3", 64), ("BOTS", 4), ("PICK", 64), ("DECO", 128)):
        require(counts[tag] <= limit, f"too many {tag} records")
    directory, offsets, items = bytearray(), bytearray(), bytearray()
    total = 0
    for kind, entries in ((INFO, {0: meta}), (GROUP, groups), (LAYER, layers)):
        directory.extend(struct.pack("<III", kind, total, len(entries)))
        for i, data in sorted(entries.items()):
            offsets.extend(struct.pack("<I", len(items)))
            items.extend(struct.pack("<II", kind << 16 | i, len(data)) + data)
            total += 1
    size = 36 + len(directory) + len(offsets) + len(items)
    require(size <= 65536 and total <= 512, "map exceeds DATA limits")
    header = struct.pack("<4s8I", b"DATA", 4, size-16, size-16, 3, total, 0, len(items), 0)
    result = bytearray(header) + directory + offsets + items
    struct.pack_into("<I", result, size-len(items)+16, checksum(result))
    return bytes(result)


def unpack(data):
    magic, version, size, swap, types, n, raw, length, extra = struct.unpack_from("<4s8I", data)
    require((magic, version, size+16, swap, types, raw, extra) == (b"DATA", 4, len(data), size, 3, 0, 0)
            and 0 < n <= 512 and len(data) <= 65536, "invalid DATA header")
    base = 72 + 4*n
    require(base+length == len(data), "invalid item area")
    field = base+16
    expected = checksum(data[:field] + bytes(4) + data[field+4:])
    require(struct.unpack_from("<I", data, field)[0] == expected, "map checksum mismatch")
    groups, layers = [], []
    doc = {"format": "T3DM/1", "groups": groups, "layers": layers}
    for offset, in struct.iter_unpack("<I", data[72:base]):
        require(offset+8 <= length, "invalid item offset")
        key, length_bytes = struct.unpack_from("<II", data, base+offset)
        pos = base+offset+8
        b = data[pos:pos+length_bytes]
        kind, i = key >> 16, key & 65535
        if kind == INFO:
            sig, ver, _, ident, w, d, name = struct.unpack("<4sIIIff12s", b)
            require((sig, ver) == (b"T3DM", 1), "unsupported map")
            doc.update(name=name.rstrip(b"\0").decode(), id=ident, bounds=[w, d])
        elif kind == GROUP:
            ver, name = struct.unpack("<I16s", b)
            groups.append({"id": i, "name": name.rstrip(b"\0").decode()})
        elif kind == LAYER:
            group, tag, ver, flags, count = struct.unpack_from("<I4sIII", b)
            tag = tag.decode("ascii")
            layer = {"id": i, "group": group, "type": tag, "version": ver, "optional": bool(flags)}
            if tag in SCHEMAS:
                layer["records"] = [decode(tag, row) for row in codec(tag).iter_unpack(b[20:])]
            else:
                layer.update(count=count, hex=b[20:].hex())
            layers.append(layer)
    # Also catches noncanonical directories, duplicate IDs, unknown flags and
    # unrecognized versions. Never silently drop bytes on an editor round trip.
    require(pack(doc) == data, "invalid or noncanonical DATA items")
    return doc


def project_text(doc):
    # One object per line keeps editor exports easy to diff. Show the shortest
    # decimal precision that still reproduces the exact float32 coordinate.
    def pretty(v):
        if isinstance(v, list):
            return [pretty(element) for element in v]
        if isinstance(v, dict):
            return {k: pretty(value) for k, value in v.items()}
        if isinstance(v, float):
            for precision in range(1, 10):
                number = float(format(v, f".{precision}g"))
                if struct.pack("<f", number) == struct.pack("<f", v):
                    return number
        return v

    def dump(value):
        return json.dumps(pretty(value), ensure_ascii=False, allow_nan=False)

    fields = [f'  "{key}": {dump(doc[key])}' for key in ("format", "id", "name", "bounds", "groups")]
    layers = []
    for layer in doc["layers"]:
        if "records" not in layer:
            layers.append("    " + dump(layer))
            continue
        header = {k: v for k, v in layer.items() if k != "records" and (k != "optional" or v)}
        rows = ",\n".join("      " + dump(r) for r in layer["records"])
        layers.append("    " + dump(header)[:-1] + ', "records": [\n' + rows + "\n    ]}")
    fields.append('  "layers": [\n' + ",\n".join(layers) + "\n  ]")
    return "{\n" + ",\n".join(fields) + "\n}\n"


def save(path, data):
    require(not path.is_symlink(), "refusing to replace symlink")
    temp = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
            temp = Path(tmp.name)
            tmp.write(data)
        os.replace(temp, path)
    finally:
        if temp:
            temp.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("pack", "unpack", "inspect"))
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    args = parser.parse_args()
    try:
        src, dst = args.source, args.output
        require((args.command == "inspect") == (dst is None), "pack/unpack require an output file")
        require(dst is None or src.resolve() != dst.resolve(), "choose a different output path")
        if args.command == "pack":
            data = pack(json.loads(src.read_text(encoding="utf-8-sig")))
            unpack(data)
            save(dst, data)
        else:
            require(src.stat().st_size <= 65536, "map exceeds 64 KiB")
            doc = unpack(src.read_bytes())
            if dst is not None:
                save(dst, project_text(doc).encode())
            else:
                print(f"{doc['name']} #{doc['id']} | DATA v4 | T3DM/1")
                for layer in doc["layers"]:
                    count = layer.get("count", len(layer.get("records", [])))
                    print(f"group {layer['group']} / layer {layer['id']}: {layer['type']} x {count}")
    except (OSError, KeyError, IndexError, AttributeError, TypeError, ValueError, OverflowError, struct.error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
