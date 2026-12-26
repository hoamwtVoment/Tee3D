#!/usr/bin/env python3
"""Pack Teeworlds default Tee and game sprites into runtime atlases.

Requires Pillow. Paths point at the DDNet installation used as the source copy.
The game sprite rectangles follow Teeworlds datasrc/content.py's 32x16 game grid.
"""
from __future__ import annotations

import json
import math
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
TEE_OUT = ROOT / "resources" / "tee"
GAME_OUT = ROOT / "resources" / "game"
PACK_W = 512
PAD = 2


def tee_sources():
    specs = []
    body = Image.open(TEE_OUT / "parts/body-standard.png").convert("RGBA")
    for name, box in {
        "tee_body_outline": (0, 0, 128, 128),
        "tee_body_fill": (128, 0, 256, 128),
        "tee_body_shadow": (0, 128, 128, 256),
        "tee_body_upper_outline": (128, 128, 256, 256),
    }.items():
        specs.append((name, "tee", body.crop(box), "body/standard.png", box, name == "tee_body_fill"))

    for part, rects in {
        "hands": {"fill": (0, 0, 64, 64), "outline": (64, 0, 128, 64)},
        "feet": {"fill": (0, 0, 64, 64), "outline": (64, 0, 128, 64)},
    }.items():
        image = Image.open(TEE_OUT / f"parts/{part}-standard.png").convert("RGBA")
        for suffix, box in rects.items():
            specs.append((f"tee_{part}_{suffix}", "tee", image.crop(box), f"{part}/standard.png", box, suffix == "fill"))

    eyes = Image.open(TEE_OUT / "parts/eyes-standard.png").convert("RGBA")
    for name, cell in {
        "tee_eyes_normal": (0, 0),
        "tee_eyes_angry": (1, 0),
        "tee_eyes_pain": (0, 1),
        "tee_eyes_happy": (1, 1),
        "tee_eyes_surprise": (0, 2),
    }.items():
        x, y = cell[0] * 64, cell[1] * 32
        box = (x, y, x + 64, y + 32)
        specs.append((name, "tee", eyes.crop(box), "eyes/standard.png", box, False))

    # The classic single-file skin is retained verbatim. These tight crops are
    # useful for callers still using the old, monolithic default skin layout.
    classic = Image.open(TEE_OUT / "default-classic.png").convert("RGBA")
    for name, box in {
        "tee_classic_head_fill": (19, 19, 78, 79),
        "tee_classic_head_outline": (113, 17, 176, 81),
    }.items():
        specs.append((name, "tee", classic.crop(box), "default-classic.png", box, False))
    return specs


# Teeworlds datasrc/content.py: set_game is a 32x16 sprite grid.
GAME_GRID = {
    "weapon_hammer_body": (2, 1, 4, 3),
    "weapon_hammer_cursor": (0, 0, 2, 2),
    "weapon_gun_body": (2, 4, 4, 2),
    "weapon_gun_cursor": (0, 4, 2, 2),
    "weapon_gun_projectile": (6, 4, 2, 2),
    "weapon_gun_muzzle_1": (8, 4, 3, 2),
    "weapon_gun_muzzle_2": (12, 4, 3, 2),
    "weapon_gun_muzzle_3": (16, 4, 3, 2),
    "weapon_shotgun_body": (2, 6, 8, 2),
    "weapon_shotgun_cursor": (0, 6, 2, 2),
    "weapon_shotgun_projectile": (10, 6, 2, 2),
    "weapon_shotgun_muzzle_1": (12, 6, 3, 2),
    "weapon_shotgun_muzzle_2": (16, 6, 3, 2),
    "weapon_shotgun_muzzle_3": (20, 6, 3, 2),
    "weapon_grenade_body": (2, 8, 7, 2),
    "weapon_grenade_cursor": (0, 8, 2, 2),
    "weapon_grenade_projectile": (10, 8, 2, 2),
    "weapon_laser_body": (2, 12, 7, 3),
    "weapon_laser_cursor": (0, 12, 2, 2),
    "weapon_laser_projectile": (10, 12, 2, 2),
    "hook_chain": (2, 0, 1, 1),
    "hook_head": (3, 0, 2, 1),
    "hud_health_full": (21, 0, 2, 2),
    "hud_health_empty": (23, 0, 2, 2),
    "hud_armor_full": (21, 2, 2, 2),
    "hud_armor_empty": (23, 2, 2, 2),
    "pickup_health": (10, 2, 2, 2),
    "pickup_armor": (12, 2, 2, 2),
    "weapon_ninja_muzzle1": (25, 0, 7, 4),
    "weapon_ninja_muzzle2": (25, 4, 7, 4),
    "weapon_ninja_muzzle3": (25, 8, 7, 4),
}


def game_sources():
    image = Image.open(GAME_OUT / "game_06.png").convert("RGBA")
    scale_x, scale_y = image.width // 32, image.height // 16
    specs = []
    for name, (cx, cy, cw, ch) in GAME_GRID.items():
        box = (cx * scale_x, cy * scale_y, (cx + cw) * scale_x, (cy + ch) * scale_y)
        specs.append((name, "game", image.crop(box), "game_06.png", box, False))
    return specs


def pack(specs, file_name: str, output_dir: Path):
    # Stable area-first shelf packing; retain a transparent 2 px gutter.
    ordered = sorted(enumerate(specs), key=lambda item: (-item[1][2].height, -item[1][2].width, item[0]))
    x = y = row_h = 0
    placements = {}
    max_y = 0
    for original_index, spec in ordered:
        name, atlas, image, source_name, source_rect, tint = spec
        need_w, need_h = image.width + PAD * 2, image.height + PAD * 2
        if need_w > PACK_W:
            raise ValueError(f"{name} too wide for pack: {need_w}")
        if x + need_w > PACK_W:
            y += row_h
            x = 0
            row_h = 0
        placements[name] = (x + PAD, y + PAD, image.width, image.height, spec)
        x += need_w
        row_h = max(row_h, need_h)
        max_y = max(max_y, y + row_h)
    pack_h = max(64, 1 << math.ceil(math.log2(max_y)))
    sheet = Image.new("RGBA", (PACK_W, pack_h), (0, 0, 0, 0))
    entries = []
    for name, (px, py, w, h, spec) in placements.items():
        _, atlas, image, source_name, source_rect, tint = spec
        sheet.alpha_composite(image, (px, py))
        entries.append({
            "name": name,
            "atlas": atlas,
            "packed": {"x": px, "y": py, "width": w, "height": h},
            "source": {"file": source_name, "x": source_rect[0], "y": source_rect[1], "width": w, "height": h},
            "tintable": tint,
        })
    sheet.save(output_dir / file_name, optimize=True)
    return {"file": file_name, "width": PACK_W, "height": pack_h, "sprites": sorted(entries, key=lambda e: e["name"])}


def generate_cpp(tee, game):
    out = [
        '#include "AssetPack.h"',
        '#include <algorithm>',
        '#include <iterator>',
        '',
        'namespace tee3d::assets {',
        'namespace {',
        'constexpr Sprite kSprites[] = {',
    ]
    for atlas in (tee, game):
        for sprite in atlas["sprites"]:
            p, s = sprite["packed"], sprite["source"]
            enum_name = "Atlas::Tee" if sprite["atlas"] == "tee" else "Atlas::Game"
            out.append(f'    {{"{sprite["name"]}", {enum_name}, {{{p["x"]}, {p["y"]}, {p["width"]}, {p["height"]}}}, {{{s["x"]}, {s["y"]}, {s["width"]}, {s["height"]}}}, {str(sprite["tintable"]).lower()}}},')
    out += [
        '};',
        '}',
        '',
        'std::span<const Sprite> Sprites() { return kSprites; }',
        '',
        'const Sprite *FindSprite(std::string_view name) {',
        '    auto it = std::find_if(std::begin(kSprites), std::end(kSprites),',
        '        [name](const Sprite &s) { return s.name == name; });',
        '    return it == std::end(kSprites) ? nullptr : &*it;',
        '}',
        '',
        'std::filesystem::path AtlasPath(const std::filesystem::path &root, Atlas atlas) {',
        '    return root / "resources" / (atlas == Atlas::Tee ? "tee/tee.png" : "game/game.png");',
        '}',
        '',
        'std::array<float, 4> Uv(const Sprite &s, int atlasWidth, int atlasHeight) {',
        '    const float w = static_cast<float>(atlasWidth);',
        '    const float h = static_cast<float>(atlasHeight);',
        '    return {s.packed.x / w, s.packed.y / h,',
        '        (s.packed.x + s.packed.width) / w,',
        '        (s.packed.y + s.packed.height) / h};',
        '}',
        '',
        '} // namespace tee3d::assets',
        '',
    ]
    (ROOT / "client/assets/AssetPack.cpp").write_text("\n".join(out), encoding="utf-8")


def main():
    tee_specs = tee_sources()
    game_specs = game_sources()
    manifest = {
        "schema": 1,
        "coordinateOrigin": "top-left; packed rectangles exclude the 2 px transparent gutter",
        "gameGrid": {"columns": 32, "rows": 16, "cellWidth": 32, "cellHeight": 32,
                     "sourceFile": "resources/game/game_06.png",
                     "sourceDefinition": "Teeworlds datasrc/content.py: set_game = SpriteSet(..., 32, 16)"},
        "sources": {
            "tee": "D:/DDNet-19.0-win64/data/skins7/{body,hands,feet,eyes}/standard.png and skins7/default.json",
            "classicTee": "D:/DDNet-19.0-win64/data/skins/default.png",
            "game": "D:/DDNet-19.0-win64/data/assets/game/game_06.png",
            "spriteDefinitions": "Teeworlds source datasrc/content.py (set_game 32x16 and named sprites)",
        },
        "atlases": {},
    }
    manifest["atlases"]["tee"] = pack(tee_specs, "tee.png", TEE_OUT)
    manifest["atlases"]["game"] = pack(game_specs, "game.png", GAME_OUT)
    manifest_path = ROOT / "resources/asset_manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    generate_cpp(manifest["atlases"]["tee"], manifest["atlases"]["game"])


if __name__ == "__main__":
    main()
