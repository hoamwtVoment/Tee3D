# Tee3D 使用指南

[返回首页](../README.zh-CN.md) · [English](guide.md) · **简体中文**

[操作](#controls) · [联机](#multiplayer) · [开服](#hosting) · [控制台](#consoles) · [从源码构建](#building-from-source) · [性能对照](#rendering-benchmark)

## 第一次进入游戏

客户端启动时进入本地 DM1，不会自动联网。

首次运行可以直接输入昵称，或点 DDNet / Teeworlds 从当前用户的配置中读取 `player_name`。使用便携安装时可点“选择文件”手动指定 .cfg。只取昵称，不执行配置命令。名字最多 16 个字符、48 个 UTF-8 字节，之后可在 Esc → 设置 → 修改名字中更改。非组队模式统一采用 default 外观，名字显示在角色上方；地形完全遮挡时不显示。

<a id="controls" name="controls"></a>

## 操作

### 移动、武器和视角

- Ninja 占第 6 槽。DM1 出生点附近的高台（X 5.12，Y 23.2，Z -3）开局 90 秒后出现，拾取 90 秒后刷新。拾取强制持刀 15 秒，单击左键沿准星冲刺，间隔 0.8 秒，单次对每个目标造成 9 点伤害，结束后恢复原武器。
- WASD 移动；空格起跳和二段跳；相对鼠标瞄准；左键使用当前道具，右键钩索，1–5 或滚轮切换。出生只带锤子和手枪，其余需要拾取。激光直射与反弹命中均为 5 点；有甲时大于 1 点的单次伤害先扣 1 血，余下优先消耗护甲。训练机器人不主动走动，被击败后约 3 秒重生。
- 空中第二次起跳后双脚变黑，落地恢复；联机和旁观同步，右下角和 Tab 头像也有提示。支持瞄准正上方及正下方的贴身对手。切换右肩、第一及第三人称时保留瞄准点，枪和钩索仍受地形阻挡。
- F5 第一人称、F6 右肩视角、F7 正面看自己。再按当前模式键回第三人称。正面视角用于展示，不反转角色朝向；其他玩家遮住镜头时会淡出。Ctrl + 滚轮或 +/- 调距离。Esc → 设置也能选视角，调整音量、灵敏度、Zoom、垂直 FOV、实时数据。启动默认第三人称。M 静音。

### 聊天和菜单

- Shift 按住移动选择表情，松开发送，回中心取消。再次打开轮盘时光标停在上次的位置。T 聊天，Enter 发送，Esc 取消；支持中文、粘贴、滚轮查看历史。输入时显示省略号，发言后头顶气泡停留约 5 秒。系统提示显示加入、改名、退出、踢出、禁言和解除禁言。发言过快或内容无效时只提示发送者。
- Esc 打开菜单并暂停本地游戏，联网时房间不暂停。切到其他窗口、鼠标移出或最小化只会释放输入，不会自动打开菜单。点回画面的第一下只恢复控制，不会攻击或出钩。Tab 看战况。

### 旁观和投票

- Esc → 游戏 → 旁观，WASD 自由移动，空格上升、Ctrl 下降，可以穿墙和穿过地板。瞄准玩家后点左键，或在 Esc → 玩家列表点“跟随视角”。左右方向键切换目标，F5/F6/F7 切换视角，第三人称滚轮调距，右键退出跟随。目标阵亡时等待其重生。
- 切换到旁观或返回游戏后，聊天栏会显示队伍变动。联机时由服务器确认后通知全房间，v0.2.2 客户端也能看到。仅换图或重复点选不重复通知。
- Esc → 发起投票：换图、踢人、移至旁观。15 秒内 F3 赞成 / F4 反对，真人过半赞成才执行，机器人不投票。离线只有本地一票。聊天栏显示发起人、提议、结果和票数（包括超时、取消、管理员强制通过或否决），不公开个人选票。

<a id="multiplayer" name="multiplayer"></a>

## 联机

### 直接连接

按 **Esc → 游戏**，点击「服务器地址」，输入房主提供的 IPv4 或 IPv4:端口，按 Enter 或点击「连接服务器」。首位玩家创建房间，最多 8 人和 4 个训练机器人；断开连接回到本地场景。

- 只输入 IPv4 时默认使用端口 `21451`。首次运行的默认地址是本机 `127.0.0.1:21451`。输入框支持 Ctrl+A 全选、Ctrl+V 粘贴、Esc 取消编辑。连接成功后，地址只写入 `%LOCALAPPDATA%\Tee3D\server.txt`；非回环地址仅在编辑时可见。
- F1 输入 `connect 127.0.0.1:21451`（用房主的地址替换示例）。`connect` 不带参数时复用当前地址，`disconnect` 断开。携带地址的连接命令不会写进控制台历史。客户端只支持 Tee 3D 房间协议。
- 如果房主使用自建证书，请先[核对证书指纹](#certificate-fingerprint)。

<a id="server-browser" name="server-browser"></a>

### 服务器列表

按 Esc → 服务器列表。进入时自动查询，也可以点击刷新。列表显示房间名、玩法、地图、在线人数和到游戏服的实测延迟。选择「加入」会沿用直连的证书校验。延迟为「—」表示没有收到测量回包，不影响尝试加入。列表不可用时点击「手动直连」。

默认查询公共列表服 `43.248.3.158:21453`（UDP）。已有配置优先：如果旧版保存了 `127.0.0.1:21453`，先退出游戏，删除 `%LOCALAPPDATA%\Tee3D\client.cfg` 中的 `master_server` 一行即可恢复公共列表。要用其他列表服，可将该项设为域名或 IPv4，可附加 `:端口`。列表与上次直连地址（`server.txt`）相互独立。

### 配置文件

两端使用 UTF-8，一行一个键值，含空格的值用双引号，注释用 `#`。配置文件只读取已知设置，不执行脚本，不要写入口令。

- [client.cfg 示例](../client/client.cfg.example)：先读取旧 `settings.txt` 再应用新设置。退出时保存到 `client.cfg`，旧文件保持不动。支持昵称、Zoom（4.65–11）、FOV（45–105）、灵敏度倍率（0.1–5）、音量（0–1）、静音和性能信息（0/1）。建议退出游戏后再手改。
- **语言**：首次取名或「设置」页右上角点 **English** 切换英文，点 **简体中文** 切回来。选项保存在 `client.cfg` 的 `language en` 或 `language zh-CN`。缺少翻译时显示中文原文。[en.txt](../resources/languages/en.txt) 每行用一个制表符隔开原文和译文，译文可调整 `{0}`、`{1}` 的位置，但不能增减占位符。
- 对战界面、计分板、旁观操作提示和新收到的系统通知会跟随语言设置。同一房间内，玩家可以用不同语言查看同一次投票。昵称、聊天原文和命令语法不翻译。旧版房间的部分通知可能仍显示中文。

<a id="hosting" name="hosting"></a>

## 开服

在 Linux x64 上解压 [Actions 构建](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml?query=branch%3Amain) 中的 `Tee3D-Linux-x64.tar.gz`，或[从源码构建](#building-from-source)。直连只需要游戏服；要让玩家浏览房间才需要列表服。

1. 用普通用户运行。在游戏服的工作目录准备 `room.pem`（证书链和匹配的私钥）和 `rcon.sha256`（高熵管理口令的 64 位十六进制 SHA-256 校验值）。这两个文件不随包分发，也不要放进仓库。
2. 将 [`server.cfg.example`](../server/server.cfg.example) 复制为 `server.cfg`，按需要调整。默认地图为 DM1，不向列表服注册。
3. 在此目录运行 `./tee3d-server`，给玩家提供地址和[证书指纹](#certificate-fingerprint)。默认游戏端口为 TCP 和 UDP `21451`。可参考 [游戏服](../server/tee3d.service)和[列表服](../mastersrv/tee3d-master.service)的 systemd 单元。

- [server.cfg 示例](../server/server.cfg.example)：放在游戏服工作目录，或用 `--config 文件路径` 指定。可配 `sv_name`、`sv_port`、`sv_map`（已安装的地图名或编号）、`sv_register` 和 `master_server`。默认不公开，设 `sv_register 1` 后重启生效。命令行 `--master` 优先并启用注册。无效配置会在启动时提示错误行并停止。
- 服务器把启动、进入、离开、换图、管理员操作和错误事件写入标准错误。使用 systemd 时可通过 `journalctl -u tee3d.service -f` 查看。事件只记录动作和座位编号等必要信息，不打印命令原文、口令或聊天正文。

<a id="certificate-fingerprint" name="certificate-fingerprint"></a>

### 证书指纹

自建房间使用不同证书时，房主可在服务端用 `openssl x509 -in room.pem -outform DER | sha256sum` 获取证书指纹。玩家从房主处核对指纹后，在 `%LOCALAPPDATA%\Tee3D\trusted\` 下创建 `IP_端口.sha256`（例如 `127.0.0.1_21451.sha256`），只写入 64 位十六进制指纹。每个地址独立校验；无此文件则使用客户端内置的证书指纹，不自动信任新证书。无需传输私钥或重新编译。

### 可选的列表服

[列表服入口](../mastersrv/Master.cpp)和[房间注册表](../mastersrv/DirectoryRegistry.cpp)位于 `mastersrv/`。在 Linux 上单独构建列表服，先执行 `cmake -S . -B build-master -DBUILD_TESTING=OFF`，再执行 `cmake --build build-master --target tee3d-master`。列表服无需地图、游戏服证书或 RCON 校验文件。

**本机联调**（Linux，在两个终端运行；游戏服仍需上文所述证书和配置）：

```sh
./tee3d-master --bind 127.0.0.1:21453
./tee3d-server --master 127.0.0.1:21453
```

- 列表服默认监听 UDP 21453；不传 `--bind` 时监听所有 IPv4 接口。游戏服的 TCP + UDP 21451 保持不变。列表服不转发游戏流量，也不下发游戏服证书指纹。
- 游戏服通过 `sv_register 1` 或 `--master` 启用注册后，用游戏 UDP 端口发起注册并回应列表服确认，正常每 10 秒续期，人数或地图变化后加快更新。超过 35 秒未续期则移出列表。
- 跨主机部署时，注册使用列表服看到的来源 IPv4 和端口；游戏端口的 TCP 和 UDP 映射需保持一致。同机部署时可让游戏服向回环地址注册，并由列表服管理员用 `--local-ip <公网IPv4>` 指定对外展示的地址。
- Linux 开启测试且安装 Python 3 与 OpenSSL 命令行工具时，`ctest --test-dir build-linux -R directory --output-on-failure` 运行协议单测及回环联调。联调使用临时测试证书、独立列表端口和回环测试房间 21452，不连接线上房间。

<a id="consoles" name="consoles"></a>

## 控制台

- **F1 本地控制台**：`help`、`status`、`connect`、`disconnect`、`volume`、`sensitivity`、`weapon` 等。按 Tab 补全，方向键翻历史，Esc 或再按 F1 关闭。
- **图像设置**：在 F1 输入 `fov`、`zoom`、`fps` 查看当前值、范围和默认值。加参数可修改，例如 `fov 75`（45–105，默认 56）、`zoom 8`（4.65–11，默认 6.75）、`fps 0`（隐藏实时数据，默认 1）。与 Esc 设置页同步，正常退出保存。`gfx_reset` 只恢复这三项。
- **F2 管理控制台**：连接后直接输入管理口令，支持粘贴原有的 `rcon_auth <密码>` 整行。认证通过后输入 `help` 查看指令。可用 `give all`（常规补给）、`give ninja`（限时刀）、`kick ID`、`force_vote yes|no`、`map <name|id>`、`reset`、`respawn`。真人 ID 1–8，机器人 101–104。离线使用独立的本机校验。F1、F2 可直接切换，两边输出、历史及补全分开。口令不回显、不记入历史。关闭窗口不等于注销；用 `rcon_logout` 注销，断开或更换房间后须重新认证。
- 客户端不包含口令。离线验证读取 `%LOCALAPPDATA%\Tee3D\Admin\rcon.sha256`。不要打包或分享本机的 `Admin` 目录。

<a id="administration-and-tuning" name="administration-and-tuning"></a>

## 聊天管理与物理调节

- `status` 查 ID。联机管理员在 F2 使用 `mute_chat 2 60` 禁言 2 号玩家 60 秒，省略秒数默认 60，可设 1–3600。到期自动解禁，`unmute_chat 2` 提前解除。只作用于当前连接，不会连带禁言后来的同号玩家。`mute` 仍控制本地声音。
- F2 认证后输入 `tune_dump` 列出 24 个参数、当前值、范围及默认值；`tune gravity` 查询一项。修改需要先认证，例如 `tune gravity 0.35`、`tune hook_length 450`。`tune_reset` 恢复全部默认值。联网时由房间统一计算并同步到客户端预测；换图保留参数，房间清空后重置。离线参数独立。
- 默认手枪间隔 `gun_fire_delay 125` 毫秒、`gun_speed 2200`；榴弹 `grenade_speed 1400`、`grenade_curvature 7`。霰弹默认即时判定，`tune shotgun_hitscan 0` 切到飞行模式后 `shotgun_speed` 生效。速度采用参考坐标，乘 1.72/41 即为每秒游戏单位。

## 自动构建与下载

推送到 `main`、推送 `v*` 标签或提交 PR 时，[GitHub Actions](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml) 会在 Windows 和 Linux 上分别构建客户端与服务端，分别运行离线测试。也可以点 **Run workflow** 手动构建。[登录 GitHub](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/download-workflow-artifacts) 后打开成功的运行记录，在 **Artifacts** 下载对应平台的包（保留 14 天）：

- `Tee3D-Win64.zip`：完整解压后运行 `tee3d.exe`，保留同目录的 `resources/`。
- `Tee3D-Client-Linux-x64.tar.gz`：解压后运行 `./tee3d`，保留 `resources/`。见 [Linux 客户端](#linux-client)。
- `Tee3D-Server-Win64.zip`：`tee3d-server.exe`、`tee3d-master.exe`、地图和配置示例，使用静态链接的 OpenSSL。
- `Tee3D-Linux-x64.tar.gz`：Ubuntu 24.04 x64 构建的游戏服 `tee3d-server`、独立列表服 `tee3d-master` 和各自的 systemd 单元。不带服务器证书、私钥或管理口令。

四个包都附带 `tee3d-mapcheck`（Windows 为 `.exe`），用于检查单张地图。CI 分别运行地图往返测试，并在上传前逐文件核对压缩包、构建结果和仓库资源；缺图、旧图和多余文件都会导致检查失败。

CI 不会连接或重启线上游戏服，`room_live` 联机测试仍需手动执行。

<a id="building-from-source" name="building-from-source"></a>

## 从源码构建

在仓库根目录执行，使用 CMake 3.20+ 和 C++20。默认在 Windows 构建客户端，在 Linux 构建游戏服和列表服。可在同一次配置中同时启用 `TEE_BUILD_CLIENT` 和 `TEE_BUILD_SERVER`。

### Windows 客户端

Windows 10/11 x64，Visual Studio 2022 安装“使用 C++ 的桌面开发”。[客户端入口](../client/main.cpp) 使用 Win32、Raw Input、Direct3D 11、XAudio2 和 Schannel。

```powershell
.\build.bat
ctest --test-dir build -C Release --output-on-failure
.\build\Release\tee3d.exe
```

<a id="linux-client"></a>

### Linux 客户端

解压 `Tee3D-Client-Linux-x64.tar.gz` 后运行 `./tee3d`。[客户端入口](../client/MainSDL.cpp) 使用 SDL2、OpenGL 4.2、GLEW、libpng、FreeType 和 OpenSSL 3。安装 DejaVu 和文泉驿正黑，或用 `TEE3D_FONT` 指定中文字体文件。手动选择昵称配置文件需要可选的 `zenity`。文中 Windows 的 `%LOCALAPPDATA%\Tee3D` 在 Linux 对应 `$XDG_CONFIG_HOME/Tee3D`，未设置时为 `~/.config/Tee3D`（含证书指纹与本地管理配置）。

Ubuntu 源码构建和离线测试如下。Xvfb、xauth 和 Pillow 用于自动检查菜单与 DM1 实际画面，正常游玩无需这些工具。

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

### Windows 服务端

解压 `Tee3D-Server-Win64.zip`，保留 `resources/maps/`。按[开服](#hosting)准备配置、证书和校验文件，在该工作目录运行 `tee3d-server.exe`。列表服 `tee3d-master.exe` 可单独运行。源码构建使用 Visual Studio 2022，设置 `VCPKG_ROOT` 指向 vcpkg 根目录。回环测试另需 PATH 中的 Python 3 和 `openssl.exe`。

```powershell
vcpkg install openssl:x64-windows-static-md
cmake -S . -B build-server -A x64 -DBUILD_TESTING=ON -DTEE_BUILD_CLIENT=OFF -DTEE_BUILD_SERVER=ON `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build-server --config Release --parallel 1
ctest --test-dir build-server -C Release --output-on-failure
```

### Linux 服务端

[游戏服入口](../server/main.cpp) 使用 OpenSSL 和 pthread。Ubuntu 需要 CMake、G++ 11+ 和 `libssl-dev`。运行时不需要 Python、美术或音频资源。

```sh
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-linux --parallel 1
ctest --test-dir build-linux --output-on-failure
```

程序输出在 `build-linux/`。开服所需配置见[开服](#hosting)。

普通地图存放在程序旁的 `resources/maps/`。两端需要相同版本的地图，修改后重新启动。详见[地图制作与分发](maps.zh-CN.md)。`tools/read_dm1.py` 用于离线分析原版 Teeworlds DM1；它不是 Tee3D 地图加载器。

<a id="networking" name="networking"></a>

## 联机协议

- `shared/`：共用场景、碰撞、视角与序列化。服务端 50 Hz 推进，客户端根据已确认输入重放尚未确认的移动、跳跃与钩索，断流时限制外推到 240 毫秒。命中、伤害和拾取由服务端结算。TCP 与 UDP 使用同一端口号。
- 使用固定证书指纹的 TLS/TCP 加入房间；聊天、投票、昵称、管理命令始终走此连接。服务端为每次连接分配独立的 UDP 通道，探测有回包后才使用。右上角和 Esc 菜单标明当前协议，UDP 中断时自动回退 TCP。
- 客户端每 20 毫秒独立发送输入，不等待快照。UDP 携带最近三个操作，按序号去重；服务端对每位玩家最后确认的快照做差分。首帧、过长数据或缺失基准时发送完整帧。其他玩家的移动使用短插值缓冲，只作用于显示，不改变碰撞判定。

### 可选联调

- `room_live` 不是默认构建目标。仅在空闲测试房间使用 `--private-check`，它会切换地图并移除测试玩家。
- 可选诊断：构建 `room_live` 目标，运行 `room_live.exe --timing-udp`、`--timing`、`--timing-full` 分别测自动协商、TCP 差分、TCP 全量。每次以一位空闲玩家接收 251 帧，输出收包间隔、应用层流量和握手耗时。
- `room_live.exe --spectator-check` 用两个客户端检查 Esc 菜单切换旁观、返回游戏的聊天广播。如果房间内没有其他真人，还会发起并否决一次换图投票，核对两端消息和地图。
- `room_live.exe --address-check` 仅测试本机 `tee3d-server --check-local` 的端口 21452。把本机测试证书的指纹写入 `%TEMP%\Tee3D-loopback-test\Tee3D\trusted\127.0.0.1_21452.sha256` 后执行，分别通过菜单和 F1 连接，不改玩家的地址配置。

<a id="rendering-benchmark" name="rendering-benchmark"></a>

## 渲染性能对照

Windows Release 下运行 `build\Release\tee3d.exe --benchmark captures\perf`，查看输出目录的 `capture.log` 和截图。不打开交互窗口，不连接房间。DM1 固定 1280×720，本地玩家分别独处、与 7 名模拟对手同场、再同时触发 12 处爆炸。每个场景两种渲染路径交替先后，同一动画帧各渲染一次；每种先预热 40 帧，再测 300 帧。

- `reference` 不做新增的视锥剔除；`culled` 是正常游戏路径；`repeat` 是相同状态重复渲染的对照截图。日志中的图元数、顶点着色器调用数取自截图帧。
- FPS 和 1% Low 分别是全部帧和最慢 3 帧的平均耗时换算值。计时含 CPU 提交和等待 GPU 完成，不含显示器同步、网络、音频和游戏模拟；不是实战帧率。调度抖动会影响极慢帧，比较时同时看中位帧时间与提交时间。

## 截图与录像

`tee3d.exe --gallery captures` 使用客户端原生绘制路径导出截图；末尾可加 `--warp`。在项目根目录运行 `.\tools\record_demo.ps1 -OutputDir .\captures\demo`，脚本调用 `--motion` 离屏渲染，再用 FFmpeg 输出 720p、30 fps、48 kHz 立体声的分段视频和 `Tee3D-demo.mp4` 合集，不录制桌面。动作回放按 120 Hz 模拟逐帧慢放，界面操作按实时速度播放。

脚本按 `capture.log` 中的完成顺序自动合并片段。首页的[短片](../media/gameplay.mp4)选取了 DM1、钩索、挥锤、霰弹、激光反弹、爆炸和正面视角。封面为主线客户端的多人渲染测试场景，不是线上房间截图。

## 图标

<img src="../icons/tee3d.png" width="72" alt="Tee3D 客户端图标"> <img src="../icons/tee3d-server.png" width="72" alt="Tee3D 服务端图标">

客户端图标使用手绘的 Tee3D 中性 Tee，服务端图标使用同一 Tee 徽章与机柜组合。SVG 源文件在 [icons/](../icons/)；Windows 客户端的多尺寸 ICO 已嵌入 `tee3d.exe`，Linux 服务端包同时附带服务端 SVG/PNG。
