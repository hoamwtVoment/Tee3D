"""Trim the supplied music to the gameplay clock; no video input is required."""
from pathlib import Path
from array import array
import argparse
import math
import random
import subprocess
import sys
import wave


def effects(path):
    """Bake short, deterministic Foley cues into the sample-accurate score."""
    with wave.open(str(path), "rb") as src:
        rate = src.getframerate()
        track = array("h", src.readframes(src.getnframes()))
    if sys.byteorder != "little":
        track.byteswap()
    rng = random.Random(41)

    def strike(start, duration, bass, air, attack=.004):
        offset = round(rate * start)
        fast = slow = 0.
        for i in range(round(rate * duration)):
            t = i / rate
            # Band-limited air displaced by the cut. Most of the noise
            # decays before the low resonance has finished pitching down.
            noise = rng.uniform(-1., 1.)
            fast += .43 * (noise - fast)
            slow += .061 * (noise - slow)
            hit = min(1., t / attack)
            decay = max(0., (duration - t) / (duration - attack))
            env = hit * hit * min(1., decay) ** 3
            phase = math.tau * (43 * t + 4.2 * (1 - math.exp(-15 * t)))
            low = math.sin(phase) + .34 * math.sin(2.07 * phase)
            sample = track[offset + i] / 32768.
            addition = env * (low * bass + air * (fast - slow) * env)
            track[offset + i] = round(32768 * (sample + addition * (1 - abs(sample))))

    strike(2.18, 1.20, .078, .045, .29)  # rumble under the ash
    strike(3.19, .29, .02, .19, .072)
    strike(3.887, .83, .13, .16)
    for at in (4.91, 5.04, 5.22, 5.39):
        strike(at, .21, .037, .093)
    strike(5.57, .97, .036, .16, .49)
    strike(6.41, .42, .038, .19, .04)
    strike(7.60, 1.28, .175, .26)
    for at in (7.85, 8.11, 8.37):
        strike(at, .21, .048, .21, .018)
    # Sparse volleys, not a continuous noise bed over the vocals.
    for i in range(16):
        at = 9.54 + 3.13 * i
        strike(at, .31, .028, .11, .025)
        strike(at + .12, .23, .012, .077, .02)
    if sys.byteorder != "little":
        track.byteswap()
    with wave.open(str(path), "wb") as dst:
        dst.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        dst.writeframes(track.tobytes())


parser = argparse.ArgumentParser()
parser.add_argument("score", type=Path)
args = parser.parse_args()
out = Path(__file__).resolve().parents[1] / "resources" / "shrine"
out.mkdir(exist_ok=True)
ffmpeg = ["ffmpeg", "-nostdin", "-v", "error", "-y", "-threads", "1",
          "-filter_threads", "1", "-filter_complex_threads", "1"]
# OST 122.140 (choir) = episode 909.746 (silhouette) = cast 1.600.
# Move only the bell transient forward. Do not shift the choir or downbeat.
subprocess.run(ffmpeg + [
    "-t", "183", "-i", args.score, "-filter_complex",
    "[0:a]asetpts=PTS-STARTPTS,asplit[b][c];"
    "[b]atrim=start=119.91:duration=1.1,asetpts=PTS-STARTPTS,"
    "afade=t=in:d=0.025,afade=t=out:st=0.32:d=0.78[bell];"
    "[c]atrim=start=120.54:duration=61.6,asetpts=PTS-STARTPTS,afade=t=in:d=0.48[choir];"
    "[bell][choir]amix=inputs=2:normalize=0,volume=0.80,afade=t=out:st=60.45:d=1.15",
    "-vn", "-ac", "1", "-ar", "48000", "-c:a", "pcm_s16le",
    out / "shrine.wav"], check=True)
effects(out / "shrine.wav")
