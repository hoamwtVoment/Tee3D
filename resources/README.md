# Tee and game sprite assets

These are original PNG sprite assets and packed copies of their useful sprites. The demo can load the packed PNGs directly and use `resources/asset_manifest.json` or `src/assets/AssetPack.h` to locate each rectangle.

## Asset sources

- `tee/default-classic.png`: the original single-image Teeworlds `default` skin.
- `tee/parts/*-standard.png` and `tee/default.json`: the split `standard` skin parts and default color settings, copied from the local DDNet 19.0 data directory.
- `game/game_06.png`: the game sprite atlas from that DDNet 19.0 installation.
- `tee/tee.png`, `game/game.png`: compact, transparent sprite sheets generated from those source images.

The game sprite names and source rectangles follow Teeworlds `datasrc/content.py`, where the game atlas is declared as a 32 by 16 grid. In the 1024 by 512 source image each grid cell is 32 by 32 pixels. The Tee part rectangles follow the 2 by 2 body, 2 by 1 hand/foot, and 2 by 4 eye sprite sets declared in the same file.

The default Tee body, hands, and feet are tintable for the red and blue teams. Outline and eyes sprites are not tintable. Render the Tee in two passes: outline first, then the colored fill, with eyes/hands/feet layered as needed. This matches `CRenderTools::RenderTee` in Teeworlds `src/game/client/render.cpp`.

## Runtime interface

`tee3d::assets::FindSprite("weapon_gun_body")` returns a `Sprite` with packed atlas and source rectangles. `AtlasPath(projectRoot, sprite.atlas)` gives the packed PNG path. `Uv(sprite, atlasWidth, atlasHeight)` returns top-left-origin UV coordinates. The C++ interface only uses the C++20 standard library; image decoding is the renderer's responsibility (Windows WIC is suitable).

## Regenerating

Run `python tools/pack_sprite_assets.py` with Python 3 and Pillow installed. The script repacks the checked-in source PNGs and rewrites the generated C++ sprite table and JSON manifest. No Python or Pillow dependency is required to build or run the game.

## License notices

- `tee/LICENSE.txt` is the skin asset notice copied from the source installation. It identifies the `default` Tee skin as Copyright Magnus Auvinen under the zlib license.
- `game/LICENSE.txt` is the source installation's Teeworlds/DDNet license and notices. The data image itself is retained from that installation as `game_06.png`; the packed sprites are unaltered crops, apart from packing onto a transparent atlas.

The manifest records each sprite's packed rectangle and its exact original source rectangle.

## Shrine

`shrine/shrine.wav` is a 61.6 s edit of the separately supplied local
《伏魔御廚子》 OST (F8BMxX4E440), not a Teeworlds asset. Use
`python tools/pack_shrine.py "<local score.mkv>"` with FFmpeg to regenerate it.
The bell is layered over the opening. Choir onset at 02:02.140 in this file's
source corresponds to 15:09.746 in episode 41 and 1.600 s in the simulation.
Low impacts, cracks and blade sounds are synthesized in the packer, not
sampled from the episode. The score is the only external shrine asset.
Geometry, brush strokes, ash,
shock waves and camera motion are rendered in real time, without any source
video, frame atlas, dialogue or narration.
