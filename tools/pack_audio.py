"""Build the demo's PCM sound bank from the user-provided audio.zip."""
import argparse
import hashlib
import json
import subprocess
import wave
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]


def variants(name, count):
    return [f"{name}-{n:02}.wv" for n in range(1, count + 1)]


SOUNDS = {
    "jump": variants("foley_foot_left", 4) + variants("foley_foot_right", 4),
    "air_jump": variants("foley_dbljump", 3),
    "swing": variants("wp_hammer_swing", 3),
    "hammer_hit": variants("wp_hammer_hit", 3),
    "pop": variants("wp_gun_fire", 3),
    "spread": variants("wp_shotty_fire", 3),
    "lob": variants("wp_flump_launch", 3),
    "burst": variants("wp_flump_explo", 3),
    "beam": variants("wp_laser_fire", 3),
    "bounce": variants("wp_laser_bnce", 3),
    "hook_launch": variants("hook_loop", 2),
    "hook_player": variants("foley_body_impact", 3),
    "hook_plate": variants("hook_attach", 3),
    "hook_miss": variants("hook_noattach", 3),
    "hurt": variants("vo_teefault_pain_short", 12),
    "frag": variants("foley_body_splat", 4),
    "spawn": variants("vo_teefault_spawn", 7),
    "pickup": ["sfx_pickup_gun.wv"],
    "switch": variants("wp_switch", 3),
    "no_ammo": variants("wp_noammo", 5),
    "land": variants("foley_land", 4),
    "hit_weak": variants("sfx_hit_weak", 3),
    "hit_strong": variants("sfx_hit_strong", 2),
    "long_hurt": variants("vo_teefault_pain_long", 2),
    "armor": variants("sfx_pickup_arm", 4),
    "heal": variants("sfx_pickup_hrt", 2),
    "pickup_lob": ["sfx_pickup_launcher.wv"],
    "pickup_spread": ["sfx_pickup_sg.wv"],
    "weapon_spawn": variants("sfx_spawn_wpn", 3),
    "ninja_pickup": ["sfx_pickup_ninja.wv"],
    "ninja_attack": variants("wp_ninja_attack", 3),
    "ninja_hit": variants("wp_ninja_hit", 3),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--out", type=Path, default=ROOT / "resources" / "audio")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    files = {}
    with ZipFile(args.archive) as pack:
        for cue, sources in SOUNDS.items():
            for n, source in enumerate(sources, 1):
                target = args.out / (f"{cue}-{n:02}.wav" if n != 1 else f"{cue}.wav")
                raw = pack.read(source)
                pcm = subprocess.run(
                    ["ffmpeg", "-v", "error", "-nostdin", "-i", "pipe:0",
                     "-ac", "1", "-ar", "48000", "-f", "s16le", "pipe:1"],
                    input=raw, stdout=subprocess.PIPE, check=True,
                    creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)
                ).stdout
                if not any(pcm) or len(pcm) % 2:
                    raise ValueError(f"Invalid PCM for {source}")
                with wave.open(str(target), "wb") as out:
                    out.setparams((1, 2, 48000, 0, "NONE", "not compressed"))
                    out.writeframes(pcm)
                files[target.name] = {"source": source, "samples": len(pcm) // 2,
                                      "source_sha256": hashlib.sha256(raw).hexdigest()}
    (args.out / "manifest.json").write_text(json.dumps(files, indent=2) + "\n", encoding="utf-8")
    print(f"{len(files)} clips / {len(SOUNDS)} cues")


if __name__ == "__main__":
    main()
