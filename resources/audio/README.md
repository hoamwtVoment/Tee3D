# Teeworlds game sound effects / 游戏音效

来源：用户上传的 audio.zip，来自 [Teeworlds / datasrc/audio](https://github.com/teeworlds/teeworlds/tree/5d682733e482950f686663c129adc4b751c8d790/datasrc/audio)。
原有 100 条音效来自该压缩包；Ninja 追加的 7 条使用本机 DDNet 19.0 的同名 WavPack
（其余 100 条输入的 SHA-256 均与原包清单一致）。拾取使用 sfx_pickup_ninja，
出刀与命中分别使用 wp_ninja_attack 和 wp_ninja_hit 的 01–03。
共 107 条音效，对应 32 种事件，不含菜单音乐。工具 tools/pack_audio.py
将 WavPack 解码、重采样为 48 kHz、16 位单声道 PCM WAV 并按事件重命名；
原始文件名、样本数与输入 SHA-256 见 manifest.json。

Sound effects from Teeworlds, copyright © 2007–2024 Magnus Auvinen and contributors.
Original contributors credited by [Teeworlds](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/license.txt):
android272, Chi11y (chi1), Crises, Daniel, Echchouik, Fisico, leovilok, Landil,
Lappi, LordSk, maikka, matricks, Pocram, red_com, serpis, SkizZ, somerunce,
Sonix, Stephanator, teetow, Ubu, Zatline.

These sounds, including the renamed and converted mono PCM versions, are made
available under [Creative Commons Attribution-ShareAlike 3.0 Unported](https://creativecommons.org/licenses/by-sa/3.0/).
The game demo and the format conversion are not official Teeworlds releases.
