"""Build native OpenGL programs from the same HLSL sources as Direct3D."""
from pathlib import Path
import subprocess
import sys
import tempfile


def source(path):
    return Path(path).read_text(encoding="utf8").split('R"hlsl(')[1].split(')hlsl"')[0]


def build(glslang, cross, output, shaders, backdrop):
    with tempfile.TemporaryDirectory() as work:
        hlsl = Path(work) / "scene.hlsl"
        spv = Path(work) / "shader.spv"
        hlsl.write_text(source(shaders) + "\n" + source(backdrop), encoding="utf8")
        lines = ["#pragma once", "namespace tee::glsl {"]
        for entry in ("VS", "VSSky", "VSUI", "PSSolid", "PSSky", "PSPlate", "PSSprite",
                      "PSDecal", "PSFont", "PSRound"):
            stage = "vert" if entry.startswith("VS") else "frag"
            subprocess.run([glslang, "-V", "-D", "-S", stage, "-e", entry,
                            "--auto-map-locations", str(hlsl), "-o", str(spv)], check=True)
            shader = subprocess.check_output([cross, str(spv), "--version", "420",
                                              "--no-es", "--fixup-clipspace"], text=True)
            lines.append(f'inline constexpr char {entry}[] = R"glsl({shader})glsl";')
        lines.append("}")
        Path(output).write_text("\n".join(lines) + "\n", encoding="utf8")


if __name__ == "__main__":
    build(*sys.argv[1:])
