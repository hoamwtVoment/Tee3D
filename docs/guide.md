# Tee3D guide

[Back to the homepage](../README.md) · **English** · [简体中文](guide.zh-CN.md)

[Controls](#controls) · [Multiplayer](#multiplayer) · [Hosting](#hosting) · [Consoles](#consoles) · [Building](#building-from-source) · [Benchmark](#rendering-benchmark)

## First launch

The client starts offline on DM1. Enter a nickname and click **进入游戏** (Play). **DDNet** and **Teeworlds** import only `player_name` from an existing configuration. For a portable installation, click **选择文件** to select a `.cfg` file. The importer doesn't run commands or change that file.

Names can contain up to 16 characters and 48 UTF-8 bytes. To rename yourself, open **Esc → 设置 → 修改名字**. In non-team play everyone uses the default skin. Terrain hides the name of a player it completely obscures.

## Controls

### Movement and combat

| Action | Input |
| :--- | :--- |
| Move and aim | **W A S D** and mouse |
| Jump / double jump | **Space** on the ground, then once in the air |
| Attack / grapple | **Left button** / hold **right button** |
| Change weapons | **1** hammer · **2** pistol · **3** shotgun · **4** grenade launcher · **5** laser, or scroll |
| Adjust camera distance | **Ctrl + wheel** or **+ / −** |
| Mute / scoreboard | **M** / hold **Tab** |

You spawn with a hammer and pistol. Pick up the other weapons on the map. To try the laser, vote for **Baseplate**. Direct and reflected laser hits both deal 5 damage. With armor, hits above 1 damage take 1 health first, then apply the rest to armor before health. Training targets stay put and respawn after about 3 seconds.

Black feet mean you've used your air jump. Land to restore it. You can see this on other players and on scoreboard portraits too.

### Camera, chat, and menus

- Start in third person. **F5** switches to first person, **F6** to an over-the-shoulder view, and **F7** faces your Tee. Press the same key again to return. F7 is for viewing your character; it doesn't reverse your aim. You can aim straight up or down. Terrain still blocks shots and hooks.
- In **Esc → 设置** (Settings), change the camera, sound, sensitivity, zoom, vertical field of view, and performance display. **Esc** pauses local play but not an online room. Returning from another window takes one click to recapture the mouse without attacking or hooking.
- Hold **Shift** and move the mouse to choose an emote. Release to send, or return to the center to cancel. The wheel remembers your last position.
- **T** opens chat. **Enter** sends, **Esc** cancels, and the wheel scrolls history. You can paste text. Other players see a typing indicator and a speech bubble for about 5 seconds. The chat also reports joins, renames, departures, kicks, and mutes. Invalid or rate-limited messages are reported only to the sender.

### Spectating and voting

- **Esc → 游戏 → 旁观** switches to free flight. Move with **W A S D**, rise with **Space**, and descend with **Ctrl**. You can fly through terrain.
- Left-click a player or use **Esc → 玩家 → 跟随视角** to follow. Use **← / →** to switch players, **F5 / F6 / F7** for views, and the wheel for third-person distance. Right-click to stop following. If the player dies, the camera waits for the respawn.
- **Esc → 游戏 → 加入游戏** returns to play. Online, the room announces confirmed team changes.
- Use **Esc → 发起投票** to change maps, kick, or move a player to spectators. Press **F3** for yes or **F4** for no within 15 seconds. A majority of eligible humans must vote yes. Bots don't vote; offline your vote decides. Chat shows the outcome and totals, not individual choices.

## Multiplayer

### Direct connection

1. Ask the host for a Tee3D room address. For a custom certificate, [check its fingerprint](#certificate-fingerprint) first.
2. Open **Esc → 游戏**, click **服务器地址**, enter an IPv4 address with an optional port, and press **Enter**. The default port is `21451`. **Ctrl+A** selects all, **Ctrl+V** pastes, and **Esc** cancels editing.
3. The first player starts the room. Up to 8 players and 4 training targets can share it. **断开连接** returns you to your offline game.

You can also press **F1** and enter `connect 127.0.0.1:21451`, replacing the example with the host's address. `connect` alone reuses the current address; `disconnect` leaves. The first default is localhost. Successful connections update `%LOCALAPPDATA%\Tee3D\server.txt`. Commands containing a connection address are omitted from console history.

### Server browser

Open **Esc → 服务器列表**. **刷新** refreshes the list, **加入** joins, and **手动直连** opens direct connect. The list shows the room name, mode, map, player count, and measured ping to the game server. A dash means the ping didn't return; you can still try joining.

The browser defaults to the public directory at `43.248.3.158:21453` (UDP). Existing settings take precedence. If an older client saved `127.0.0.1:21453`, close the game and remove the `master_server` line from `%LOCALAPPDATA%\Tee3D\client.cfg` to use the public list. To use another directory, set that key to a hostname or IPv4 address with an optional port. This doesn't change the last direct connection. Both join methods check the room certificate.

### Configuration

Both programs read UTF-8 settings, one per line. Double-quote values containing spaces and use `#` for comments. Config files aren't scripts. Keep passwords out of them.

- [Client example](../client/client.cfg.example): the game reads legacy `settings.txt` first, then `client.cfg`. On exit it saves the latter without changing the old file. Edit it while the game is closed. It supports nickname, zoom (4.65–11), FOV (45–105), sensitivity (0.1–5), volume (0–1), mute, performance display, and directory address.
- **Language:** choose **English** on the first-run name screen or at the top of Settings (设置). Choose **简体中文** to switch back. The choice is saved as `language en` or `language zh-CN` in `client.cfg`. Missing entries in [en.txt](../resources/languages/en.txt) fall back to Chinese.
- The HUD, scoreboard, spectator controls and new system notices use your language. Players in the same room can read a vote in different languages. Names, chat messages and command syntax stay as written. Older servers may send some notices in Chinese.
- [Server example](../server/server.cfg.example): use `server.cfg` in the working directory or pass `--config path`. Set `sv_name`, `sv_port`, `sv_map` (installed map name or numeric ID), `sv_register`, and `master_server`. Invalid configuration stops startup and reports the line number.

## Hosting

1. Extract the entire platform bundle to a writable folder. Double-click `tee3d-server.exe` on Windows or run `./tee3d-server` there as an unprivileged user in a Linux terminal. No directory daemon is required.
2. First launch creates `room.pem` (certificate and private key) and `rcon.sha256` (admin password verifier). **Save the RCON password shown once in the terminal**. Redirected output omits it. To reset it, stop the room, move only `rcon.sha256` aside and restart in a terminal. Keep both files private.
3. Edit the bundled `server.cfg` and restart to apply changes. Rooms start unlisted on DM1. When upgrading, preserve your settings and credentials. For a source build, copy the [example](../server/server.cfg.example).
4. Keep the window open. Share the address and [certificate fingerprint](#certificate-fingerprint) with players. The default port is `21451` for both TCP and UDP. On the same PC, press F1 and enter `connect 127.0.0.1:21451`.

For systemd, see the [room](../server/tee3d.service) and [directory](../mastersrv/tee3d-master.service) units. The room logs startup, joins, departures, map changes, admin actions, and errors to stderr. Use `journalctl -u tee3d.service -f` to follow it. Logs omit raw commands, passwords, and chat text.

### Certificate fingerprint

If no fingerprint has been saved for this address and the built-in pin does not match, the client asks before joining. Compare both rows (64 hex digits) with the SHA-256 fingerprint shown in the host’s terminal. Accept only an exact match. Esc cancels without saving. The client verifies the saved fingerprint in a new handshake before exchanging game data.

Pins are stored per address in `%LOCALAPPDATA%\Tee3D\trusted\IP_PORT.sha256`. A changed pin blocks the connection. If the host actually replaced the certificate, independently confirm the change before moving that address’s file aside and checking the new fingerprint.

### Optional directory

The [directory daemon](../mastersrv/Master.cpp) and [room registry](../mastersrv/DirectoryRegistry.cpp) live in `mastersrv/`. To build only the directory on Linux, run `cmake -S . -B build-master -DBUILD_TESTING=OFF` followed by `cmake --build build-master --target tee3d-master`. It needs no game maps, room certificate or RCON verifier.

For a local test, start these in **separate terminals**. The room still needs the files above.

```sh
./tee3d-master --bind 127.0.0.1:21453
./tee3d-server --master 127.0.0.1:21453
```

- The directory listens on UDP `21453` by default, on all IPv4 interfaces unless given `--bind`. It neither relays gameplay nor supplies certificate pins.
- Set `sv_register 1` and restart the room to advertise. The `--master` option overrides the configured address and enables registration. The game server registers from its game UDP port and normally renews every 10 seconds. The list drops entries after 35 seconds without renewal.
- The directory uses the IPv4 address and port it sees. Map TCP and UDP to the same external game port. On a shared host, a room can register over loopback and the directory can use `--local-ip <public IPv4>` for its public listing.
- With Python 3 and the OpenSSL CLI installed, run `ctest --test-dir build-linux -R directory --output-on-failure` for protocol and loopback tests. These use a temporary certificate, a separate directory port, and a local room on port 21452.

## Consoles

- **F1 — local.** Read the activity log or enter `help`, `status`, `connect`, `disconnect`, `volume`, `sensitivity`, or `weapon`. **Tab** completes commands, arrow keys browse history, and **Esc** closes the console.
- **Graphics.** Enter `fov`, `zoom`, or `fps` to inspect values and ranges. Try `fov 75`, `zoom 8`, or `fps 0` to hide performance stats. `gfx_reset` resets only these three to 56, 6.75, and 1. Changes appear in Settings and persist on normal exit.
- **F2 — administration.** Enter the password when prompted, then use `help`. Pasting an existing `rcon_auth <password>` line also works. The password isn't echoed or added to history. F1 and F2 have separate output, completion, and histories. Closing the console doesn't sign you out; use `rcon_logout`. Reconnects require authentication again.
- Offline admin verification is separate and reads `%LOCALAPPDATA%\Tee3D\Admin\rcon.sha256`. Don't distribute that directory.

## Administration and tuning

- Use `status` for IDs (players 1–8, bots 101–104). F2 commands include `give all`, `kick ID`, `force_vote yes|no`, `map <name|id>`, `reset`, and `respawn`.
- `mute_chat 2 60` silences player 2 for 60 seconds. The duration defaults to 60 and accepts 1–3600. `unmute_chat 2` ends it early. Mutes belong to the connection, not future occupants of that slot. `mute` controls local sound.
- `tune_dump` lists the 24 parameters with ranges and defaults. Query with `tune gravity`, change with `tune gravity 0.35` or `tune hook_length 450`, and restore with `tune_reset`. Rooms synchronize tuning with prediction, keep it across maps, and reset it when empty. Offline settings are separate.
- Defaults include `gun_fire_delay 125` ms, `gun_speed 2200`, `grenade_speed 1400`, and `grenade_curvature 7`. Shotguns use hitscan by default; `tune shotgun_hitscan 0` enables projectiles and `shotgun_speed`. Multiply reference speeds by 1.72/41 for game units per second.

## Building from source

Use CMake 3.20+ and C++20 from the repository root. [CI](../.github/workflows/ci.yml) builds and runs offline tests for both platforms. [Sign in to GitHub](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/download-workflow-artifacts) and open a successful run for the Windows ZIP or Linux tarball under **Artifacts**. Retention is 14 days. Each archive contains one folder with the client, room server, directory, `tee3d-mapcheck`, shared assets, `server.cfg` and quick start instructions. CI checks every file against the build and checkout, then extracts the package to test first launch, certificate confirmation, loopback joining and restart. CI doesn't deploy servers or run live-room tests.

The default targets are the client on Windows and both servers on Linux. Enable both `TEE_BUILD_CLIENT` and `TEE_BUILD_SERVER` to build all three locally.

### Windows client

Use Windows 10/11 x64 and Visual Studio 2022 with **Desktop development with C++**. The [client](../client/main.cpp) uses Win32, Raw Input, Direct3D 11, XAudio2, and Schannel.

```powershell
.\build.bat
ctest --test-dir build -C Release --output-on-failure
.\build\Release\tee3d.exe
```

### Linux client

Extract `Tee3D-Linux-x64.tar.gz`, keep `resources/` next to the executable and run `./tee3d`. The [Linux client](../client/MainSDL.cpp) uses SDL2, OpenGL 4.2, GLEW, libpng, FreeType and OpenSSL 3. Install DejaVu and WenQuanYi Zen Hei or set `TEE3D_FONT` to a Chinese font file. The optional profile file picker uses `zenity`. For all paths in this guide, replace `%LOCALAPPDATA%\Tee3D` with `$XDG_CONFIG_HOME/Tee3D` (default `~/.config/Tee3D`), including certificate pins and offline admin settings.

Build and test on Ubuntu as follows. Xvfb, xauth and Pillow are only needed for automated checks of real menu and DM1 frames.

```sh
sudo apt-get install cmake g++ libsdl2-dev libglew-dev libgl-dev libpng-dev libfreetype-dev \
  libssl-dev glslang-tools spirv-cross fonts-wqy-zenhei fonts-dejavu-core \
  libgl1-mesa-dri xvfb xauth python3-pil
cmake -S . -B build-client -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DTEE_BUILD_CLIENT=ON -DTEE_BUILD_SERVER=OFF -DPython3_EXECUTABLE=/usr/bin/python3
cmake --build build-client --parallel 1
ctest --test-dir build-client --output-on-failure
./build-client/tee3d
```

### Windows server

Extract `Tee3D-Win64.zip` and keep `resources/maps/`. Double-click `tee3d-server.exe` and follow [Hosting](#hosting). The directory, `tee3d-master.exe`, runs independently. For a source build, use Visual Studio 2022 and set `VCPKG_ROOT` to the vcpkg installation. The loopback test also needs Python 3 and `openssl.exe` on PATH.

```powershell
vcpkg install openssl:x64-windows-static-md
cmake -S . -B build-server -A x64 -DBUILD_TESTING=ON -DTEE_BUILD_CLIENT=OFF -DTEE_BUILD_SERVER=ON `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build-server --config Release --parallel 1
ctest --test-dir build-server -C Release --output-on-failure
```

### Linux server

The [server](../server/main.cpp) uses OpenSSL and pthreads. On Ubuntu, install CMake, G++ 11+, and `libssl-dev`. Runtime doesn't require Python, textures, or audio.

```sh
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-linux --parallel 1
ctest --test-dir build-linux --output-on-failure
```

The binaries are in `build-linux/`. See [Hosting](#hosting) before starting a room. [read_dm1.py](../tools/read_dm1.py) analyzes the source map offline. Tee3D's DM1 adapts the layout in 3D; the tool isn't a general Teeworlds map loader.

Install matching `.map` files in `resources/maps/` next to the client and the room executable. Restart both after edits. Edit the JSON projects in `maps/`, run `python tools/maptool.py pack maps/dm1.json build/dm1.map`, then validate the DATA v4 output with `tee3d-mapcheck` before installation. See the [map format and example (Chinese)](maps.zh-CN.md).

## Networking

The server simulates movement at 50 Hz and resolves hits, damage, and pickups. The client replays unacknowledged inputs and limits extrapolation to 240 ms. Interpolation smooths remote players on screen without changing collisions.

Clients join over a pinned TLS/TCP connection. Chat, voting, nicknames, and administration stay on it. After a successful probe, gameplay can use a per-connection UDP channel with TCP fallback. The HUD and Esc menu show the current transport.

Input goes out every 20 ms without waiting for a snapshot. UDP carries three recent inputs. The server deduplicates sequence numbers and builds deltas against each player's acknowledged snapshot. It sends full frames when needed.

### Optional live tests

Build the separate `room_live` target. Use `--private-check` only in an empty test room: it switches maps and removes players.

- `room_live.exe --timing-udp`, `--timing`, and `--timing-full` measure automatic transport selection, TCP deltas, or full TCP snapshots over 251 frames.
- `--spectator-check` uses two clients to check team announcements. If alone, they also propose and reject a map vote.
- `--address-check` checks a local `tee3d-server --check-local` on port 21452 using the menu and F1. Place the test certificate fingerprint in `%TEMP%\Tee3D-loopback-test\Tee3D\trusted\127.0.0.1_21452.sha256` first.

## Rendering benchmark

Run `build\Release\tee3d.exe --benchmark captures\perf` for screenshots and `capture.log`. This offline test alternates reference and culled draws of identical frames at 1280×720 on DM1, with 40 warm-up and 300 measured frames per path. Scenes cover a solo player, seven simulated opponents, and 12 simultaneous explosions.

`reference` omits the extra frustum culling, `culled` is the game path, and `repeat` is a control draw. Primitive and vertex-shader counts refer to the captured frame. FPS uses all frames; 1% low uses the slowest three. Timings include CPU submission and GPU completion but exclude display sync, networking, audio, and simulation. Compare median frame and submission times too.

## Screenshots and video

`tee3d.exe --gallery captures` exports native game frames. Append `--warp` for software rendering. From the project root, `.\tools\record_demo.ps1 -OutputDir .\captures\demo` uses the client's offscreen recorder and FFmpeg to create 720p clips at 30 fps with 48 kHz stereo, plus a combined reel. The recorder uses slow motion for action and real time for UI. It doesn't record the desktop.

The [17-second cut](../media/gameplay.mp4) shows DM1, the hook, hammer, shotgun, a laser bounce, a grenade blast, and the front camera. The cover is an in-engine multiplayer benchmark scene, not a live server screenshot.

## Icons

<img src="../icons/tee3d.png" width="72" alt="Client icon"> <img src="../icons/tee3d-server.png" width="72" alt="Server icon">

The [icon sources](../icons/) pair a hand-drawn Tee with a server rack for the dedicated server. The Windows client embeds a multi-size ICO. The Linux archive includes the server SVG and PNG.
