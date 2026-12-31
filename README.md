<h1 align="center"><img src="icons/tee3d.png" width="44" alt=""> Tee3D</h1>

<p align="center">
  <strong>English</strong> · <a href="README.zh-CN.md">简体中文</a>
</p>

<p align="center">
  <strong>What would Teeworlds feel like in 3D?</strong><br>
  Double jump between the islands of DM1, hook a rival out of the air, and bring down the hammer.
</p>

<p align="center">
  <a href="#play-on-windows"><strong>Get the game</strong></a> ·
  <a href="media/gameplay.mp4?raw=true"><strong>Watch 17 seconds of gameplay</strong></a> ·
  <a href="docs/guide.md#hosting">Host a room</a> ·
  <a href="docs/guide.md#building-from-source">Build from source</a>
</p>

[![A hammer-wielding Tee facing four opponents with hooks out on DM1](media/tee3d.png)](media/gameplay.mp4)

**Tee3D** is an independent 3D arena shooter inspired by [Teeworlds](https://www.teeworlds.com/). Practice offline against four stationary targets or play with up to **8 players** on a dedicated server. Tee3D uses its own network protocol, so you need a Tee3D server, not a Teeworlds or DDNet server.

## Play Tee3D

1. Sign in to GitHub and open the [latest successful build on `main`](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml?query=branch%3Amain+status%3Asuccess). Under **Artifacts**, download **`Tee3D-Win64.zip`**. Builds expire after 14 days. [No download available?](docs/guide.md#building-from-source)
2. Extract the **whole archive** and run `tee3d.exe` on Windows 10 or 11 (x64). Keep `resources/` beside the executable.
3. Pick a nickname and click **进入游戏** (Play). You start offline on DM1 with a hammer and pistol. Pick up a shotgun or grenade launcher on the outer islands. To practice laser bounces, vote for **Baseplate**.

**Joining friends?** Open **Esc → 服务器列表** (Servers) to browse public rooms. No setup is needed on a fresh install. You can also [choose another directory](docs/guide.md#server-browser) or enter the host's `IPv4:port` under **Esc → 游戏** (Game) and press **Enter**.

**Hosting?** Run `tee3d-server.exe` from the same folder and leave it open. The bundle includes `server.cfg`. On the same PC, press F1 and enter `connect 127.0.0.1:21451`, then compare fingerprints. [Hosting guide](docs/guide.md#hosting)

**On Linux**, extract `Tee3D-Linux-x64.tar.gz` and run `./tee3d` from the extracted directory. You need OpenGL 4.2 and a Chinese font. [Dependencies and source build](docs/guide.md#linux-client)

## Learn the ropes

| Move | Controls |
| :--- | :--- |
| Move and double jump | **W A S D** · **Space** to jump, then again in midair |
| Aim, fire, and hook | **Mouse** to aim · **Left click** to attack · **Hold right click** to hook |
| Switch weapons | **1–5** or **mouse wheel** |
| Ninja (slot 6) | Pick up the blade on DM1 to wear the Ninja suit. **Left-click** to draw the blade and dash. Your previous weapon and appearance return after 15 seconds. |
| Change perspective | **F5** first person · **F6** over the shoulder · **F7** front view · press again for third person |
| Talk and react | **T** to chat · hold **Shift** for emotes · **Tab** for scores |
| Vote | **F3** yes · **F4** no |

**Watch your feet.** If they've turned black, you've spent your second jump. Hook the edge of a platform to save yourself. Landing restores the jump.

| DM1 · Find a route across the islands | Baseplate · Bank a laser off the floor |
| :---: | :---: |
| ![The central bridge and floating platforms of DM1](media/dm1.png) | ![A laser bouncing off the floor into a target on Baseplate](media/laser.png) |

## For players and server hosts

[![CI](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml)

- **Client** — [Full controls and spectating](docs/guide.md#controls) · [Client settings](client/client.cfg.example) · [F1 and F2 consoles](docs/guide.md#consoles)
- **Server** — [Hosting and certificate setup](docs/guide.md#hosting) · [Server settings](server/server.cfg.example) · [Room administration](docs/guide.md#administration-and-tuning)
- **Development** — [C++20 build and tests](docs/guide.md#building-from-source) · [Networking](docs/guide.md#networking) · [Rendering benchmarks](docs/guide.md#rendering-benchmark)

### Ninslash

On Windows, choose **Settings → Switch to Ninslash mode**. Confirming ends the current session. Use **Switch to classic Tee3D** in Settings to return. Start with `tee3d.exe --classic` to bypass the saved mode. If the optional assets fail to load, the client returns to classic. This switch does not disable the Ninja weapon.

The modes share your name, audio, camera and sensitivity settings, but remember different server addresses. Ninslash has a separate wardrobe, backpack (I), armory (F9), seeded arenas and bots. Its menus are primarily in Chinese.

For multiplayer, run `./tee3d-ninslash-server --port 21454` from the Linux bundle and enter that port in the Windows Ninslash client. The default port is 21451, so choose a different one if the classic server is running. The protocols are not interchangeable. On first start the server creates its own identity in `./ninslash/`. Save the RCON password shown once in an interactive terminal. Compare the full SHA-256 fingerprint with the host before accepting a new room. To reuse an existing Ninslash identity, pass `--state-dir PATH` pointing to its directory.

## Community and credits

[Report a bug](https://github.com/hoamwtVoment/Tee3D/issues) · [Pull requests](https://github.com/hoamwtVoment/Tee3D/pulls) · **QQ group** 698247601 · **Author QQ** 3592165443

| Contributor | Role |
| :--- | :--- |
| [hoamwtvoment](https://github.com/hoamwtVoment) | Founder and developer |
| [100123](https://github.com/1001230021), [101024](https://github.com/101024awa), [kghlkjo (kg)](https://github.com/kghlk), 假分身 | Playtesting |
| [bau](https://github.com/bauy4u) | Playtesting and gameplay development: DDRace and hammerfly |
| ffs ([CometOnOrbit](https://github.com/CometOnOrbit) / [ST-Chara](https://github.com/ST-Chara)) | Shared Tee3D with the Teeworlds community and contributed the [Ninslash prototype, 3D menu, and seeded arenas](https://github.com/hoamwtVoment/Tee3D/pull/2) |

**AI-assisted development:** GPT-6.3 Astra.

Thanks to the Teeworlds and [DDNet](https://ddnet.org/) communities. See the [sprite sources and credits](resources/README.md) and [sound credits](resources/audio/README.md).

<details>
<summary>But why?.</summary>

<a href="media/but-why.png"><img src="media/but-why.png" width="480" alt="The QQ group keeps asking the same question: But why?."></a>

</details>
