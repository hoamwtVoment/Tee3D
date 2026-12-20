# Tee 3D v0.2.4 — 原生 3D 对战演示

[![CI](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml)

客户端和服务器是独立的 C++20 程序。启动客户端为本地 DM1，不会自动联网。按 Esc → 游戏，点击「服务器地址」，输入房主提供的 IPv4 或 IPv4:端口，按 Enter 或点击「连接服务器」。首位玩家创建房间，最多 8 人和 4 个训练机器人；断开连接回到本地场景。

首次运行可以直接输入昵称，或点 DDNet / Teeworlds 从当前用户的配置中读取 `player_name`。使用便携安装时可点“选择文件”手动指定 .cfg。只取昵称，不执行配置命令。名字最多 16 个字符、48 个 UTF-8 字节，之后可在 Esc → 设置 → 修改名字中更改。非组队模式统一采用 default 外观，名字显示在角色上方；地形完全遮挡时不显示。

## 自动构建与下载

推送到 `main`、推送 `v*` 标签或提交 PR 时，[GitHub Actions](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml) 会并行构建 Windows 客户端与 Linux 服务端，分别运行离线测试。也可以点 **Run workflow** 手动构建。打开成功的运行记录，在 **Artifacts** 下载对应平台的包（保留 14 天）：

- `Tee3D-Win64.zip`：完整解压后运行 `tee3d.exe`，保留同目录的 `resources/`。
- `Tee3D-Linux-x64.tar.gz`：Ubuntu 24.04 x64 构建的 `tee3d-server` 和 `tee3d.service`。不带服务器证书、私钥或管理口令。

CI 不会连接或重启线上游戏服，`room_live` 联机测试仍需手动执行。

## 源码目录

旧版 `src/` 已拆到下列目录，入口分别为 `client/main.cpp` 和 `server/main.cpp`。

- `client/`：Windows 10/11，Win32、Raw Input、Direct3D 11、XAudio2、Schannel。Visual Studio 2022 安装 C++ 桌面组件，运行 `build.bat`。分发只需 `build/Release/tee3d.exe` 与同目录的 `resources/`。
- `server/`：独立的 Linux C++ 房间进程，依赖系统 OpenSSL、pthread，不加载美术和声音，不需要 Python。Ubuntu 在安装 CMake、G++ 11+ 和 libssl-dev 后运行 `cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF`，再运行 `cmake --build build-linux --target tee3d-server`。用非 root 的 tee3d 账号启动，工作目录内需要 room.pem（证书和私钥）与 rcon.sha256（随机高熵口令的 SHA-256 十六进制校验值）。部署单元见 server/tee3d.service。自建服务器证书指纹的配置见下文。
- `shared/`：共用场景、碰撞、视角与序列化。服务端 50 Hz 推进，客户端根据已确认输入重放尚未确认的移动、跳跃与钩索，断流时限制外推到 240 毫秒。命中、伤害和拾取由服务端结算。TCP 与 UDP 使用同一端口号。
- `tests/`：`ctest --test-dir build -C Release --output-on-failure`。room_live 为独立可选联网测试，非默认目标。仅空闲测试房间允许加 --private-check，此测试还会执行换图和移除测试玩家。
- `tools/read_dm1.py` 离线分析用户提供的 dm1.map。shared/Arena.cpp 是按图中平台、出生点和道具布局手工调整纵深的 3D 空岛版本，非通用 .map 加载器。原 Baseplate 仍可通过换图投票使用。

## 联机

- 只输入 IPv4 时默认使用端口 `21451`。首次运行的默认地址是本机 `127.0.0.1:21451`。输入框支持 Ctrl+A 全选、Ctrl+V 粘贴、Esc 取消编辑。连接成功后，地址只写入 `%LOCALAPPDATA%\Tee3D\server.txt`；非回环地址仅在编辑时可见。
- F1 输入 `connect 127.0.0.1:21451`（用房主的地址替换示例）。`connect` 不带参数时复用当前地址，`disconnect` 断开。携带地址的连接命令不会写进控制台历史。客户端只支持 Tee 3D 房间协议。
- 自建房间使用不同证书时，房主可在服务端用 `openssl x509 -in room.pem -outform DER | sha256sum` 获取证书指纹。玩家从房主处核对指纹后，在 `%LOCALAPPDATA%\Tee3D\trusted\` 下创建 `IP_端口.sha256`（例如 `127.0.0.1_21451.sha256`），只写入 64 位十六进制指纹。每个地址独立校验；无此文件则使用客户端内置的证书指纹，不自动信任新证书。无需传输私钥或重新编译。

- 使用固定证书指纹的 TLS/TCP 加入房间；聊天、投票、昵称、管理命令始终走此连接。服务端为每次连接分配独立的 UDP 通道，探测有回包后才使用。右上角和 Esc 菜单标明当前协议，UDP 中断时自动回退 TCP。
- 客户端每 20 毫秒独立发送输入，不等待快照。UDP 携带最近三个操作，按序号去重；服务端对每位玩家最后确认的快照做差分。首帧、过长数据或缺失基准时发送完整帧。其他玩家的移动使用短插值缓冲，只作用于显示，不改变碰撞判定。
- 可选诊断：构建 `room_live` 目标，运行 `room_live.exe --timing-udp`、`--timing`、`--timing-full` 分别测自动协商、TCP 差分、TCP 全量。每次以一位空闲玩家接收 251 帧，输出收包间隔、应用层流量和握手耗时。
- `room_live.exe --spectator-check` 用两个客户端检查 Esc 菜单切换旁观、返回游戏的聊天广播。如果房间内没有其他真人，还会发起并否决一次换图投票，核对两端消息和地图。
- `room_live.exe --address-check` 仅测试本机 `tee3d-server --check-local` 的端口 21452。把本机测试证书的指纹写入 `%TEMP%\Tee3D-loopback-test\Tee3D\trusted\127.0.0.1_21452.sha256` 后执行，分别通过菜单和 F1 连接，不改玩家的地址配置。

## 操作

- WASD 移动；空格起跳和二段跳；相对鼠标瞄准；左键使用当前道具，右键钩索，1–5 或滚轮切换。出生只带锤子和手枪，其余需要拾取。激光直射与反弹命中均为 5 点；有甲时大于 1 点的单次伤害先扣 1 血，余下优先消耗护甲。训练机器人不主动走动，被击败后约 3 秒重生。
- 空中第二次起跳后双脚变黑，落地恢复；联机和旁观同步，右下角和 Tab 头像也有提示。抬头能命中正上方紧贴的对手，隔着平台不能打中。
- F5 第一人称、F6 右肩视角、F7 正面看自己。再按当前模式键回第三人称。正面视角用于展示，不反转角色朝向；其他玩家遮住镜头时会淡出。Ctrl + 滚轮或 +/- 调距离。Esc → 设置也能选视角，调整音量、灵敏度、Zoom、垂直 FOV、实时数据。启动默认第三人称。M 静音。
- Shift 按住移动选择表情，松开发送，回中心取消。T 聊天，Enter 发送，Esc 取消；支持中文、粘贴、滚轮查看历史。输入时显示省略号，发言后头顶气泡停留约 5 秒。系统提示显示加入、退出、踢出、禁言和解除禁言。
- Esc 打开菜单并暂停本地游戏，联网时房间不暂停。切到其他窗口、鼠标移出或最小化只会释放输入，不会自动打开菜单。点回画面的第一下只恢复控制，不会攻击或出钩。Tab 看战况。
- Esc → 游戏 → 旁观，WASD 自由移动，空格上升、Ctrl 下降，可以穿墙和穿过地板。瞄准玩家后点左键，或在 Esc → 玩家列表点“跟随视角”。左右方向键切换目标，F5/F6/F7 切换视角，第三人称滚轮调距，右键退出跟随。目标阵亡时等待其重生。
- 切换到旁观或返回游戏后，聊天栏会显示队伍变动。联机时由服务器确认后通知全房间，v0.2.2 客户端也能看到。仅换图或重复点选不重复通知。
- Esc → 发起投票：换图、踢人、移至旁观。15 秒内 F3 赞成 / F4 反对，真人过半赞成才执行，机器人不投票。离线只有本地一票。聊天栏显示发起人、提议、结果和票数（包括超时、取消、管理员强制通过或否决），不公开个人选票。
- F1 控制台：help、status、connect、disconnect、volume、sensitivity、fps、zoom 等。管理员先输入 `rcon_auth <密码>`，然后才能使用 give all、kick ID、force_vote yes/no、map dm1/baseplate、reset、respawn。真人 ID 1–8，机器人 101–104。输入 rcon_logout 注销；断开后须重新认证。
- **伏魔御厨子**：管理员认证后输入 `give shrine`，关闭控制台按 **R** 消耗一次。独立于武器栏，不在地图、出生装备或 `give all` 内。结印中或展开后再按 **R**，斩击与神社碰撞立即停止，画面与音乐在 0.9 秒内收尾，不返还道具。移动、攻击或钩索只退出特写。神社会根据周围地形调整朝向和高度，领域中心仍在释放点。死亡、旁观、重生或换图清除道具和领域。
- **地形切割**：展开 0.6 秒后开始切割，第二刀后每 3 秒尝试切一块，场内最多 20 块。碎块有 5 至 8 条边，大小、落点、浮动频率和高度各不相同。平台能载人，可起跳、钩挂。悬空平台会留下通往下层的洞，最底层则留下可跳出的坑。领域结束或取消后，碎块载着站在上面的 Tee 落回原位；归位前仍有实体碰撞。联机时请使用新版客户端同步切口和高度。
- **斩击**：地面、墙面和空中的刀光以地图坐标和展开时间定位，视角切换不改变落点。目标身上的交叉斩跟随角色移动，视觉连击不额外结算伤害。
  - 按下时固定中心，1.6 秒后展开，持续 60 秒。开放式结界按本集缩小后的半径 140 计算，必中不受墙体遮挡，范围边缘可以自由进出。每秒五轮「捌」命中其他存活角色，按护甲增加伤害；「解」切断投射物、暂时清除拾取物。
  - 神社从地面升起，台基、立柱、上下颚、角骨堆和屋顶有临时碰撞，可以落脚和挂钩。消失时撤去碰撞并松开附着的钩索，不改地图本身。
  - 联机需更新房间服务端和客户端。旧客户端仍可加入，但看不到演出；只有施术者会自动切镜。
- 客户端不包含口令。管理员本机独立存放在 %LOCALAPPDATA%\Tee3D\Admin，RCON.txt 内为完整认证指令，请勿打包分享该目录。

## 聊天管理与物理调节

- `status` 查 ID。联机管理员使用 `mute_chat 2 60` 禁言 2 号玩家 60 秒，省略秒数默认 60，可设 1–3600。到期自动解禁，`unmute_chat 2` 提前解除。只作用于当前连接，不会连带禁言后来的同号玩家。`mute` 仍控制本地声音。
- F1 输入 `tune_dump` 列出 24 个参数、当前值、范围及默认值；`tune gravity` 查询一项。修改需要先认证，例如 `tune gravity 0.35`、`tune hook_length 450`。`tune_reset` 恢复全部默认值。联网时由房间统一计算并同步到客户端预测；换图保留参数，房间清空后重置。离线参数独立。
- 默认手枪间隔 `gun_fire_delay 125` 毫秒、`gun_speed 2200`；榴弹 `grenade_speed 1400`、`grenade_curvature 7`。霰弹默认即时判定，`tune shotgun_hitscan 0` 切到飞行模式后 `shotgun_speed` 生效。速度采用参考坐标，乘 1.72/41 即为每秒游戏单位。

## 画面检查

`tee3d.exe --shrine captures/shrine/stills` 离屏导出领域关键帧、升起过程和取消后的画面。改为 `--shrine-intro` 只导出 640×360 的开场，或用 `--shrine-clip` 导出含正面视角的前 14 秒。两种序列均为 24 fps，从第 0 帧配上 `resources/shrine/shrine.wav`。

`tee3d.exe --shrine-cancel captures/shrine/cancel` 在 DM1 东侧墙边以 24 fps 依次录制结印取消、移动退出特写、正面视角展开和再次取消。`wall.png` 为独立侧上方机位，`capture.log` 每帧记录帧号、领域时间、碰撞体组数、退场进度、音轨时间、音量、神社基座坐标与击杀数。

`tee3d.exe --shrine-shards captures/shrine/shards` 用独立机位拍摄 DM1 桥面被切开、碎块载人升空和取消归位。日志各列依次为帧号、领域时间、碎块数、Tee 落地状态、音轨时间、音量、脚下高度、原位置是否有支撑。

`tee3d.exe --shrine-field captures/shrine/field` 在 DM1 录制全图、近墙和目标受击画面。第 46 和 81 帧不推进模拟，分别补拍 `other-46.png` 和 `other-81.png`，可对照检查不同视角下的斩击落点。

`tee3d.exe --gallery captures` 使用客户端原生绘制路径导出截图；末尾可加 `--warp`。在项目根目录运行 `.\tools\record_demo.ps1 -OutputDir .\captures\v0.2.3`，脚本调用 `--motion` 离屏渲染，再用 FFmpeg 输出 720p、30 fps、48 kHz 立体声的分段视频和 `Tee3D-demo.mp4` 合集，不录制桌面。动作回放按 120 Hz 模拟逐帧慢放，界面操作按实时速度播放。

脚本按 `capture.log` 中的完成顺序自动合并所有片段。v0.2.3 共 12 段：DM1、视角切换、二段跳、镜头遮挡、挥锤、钩索、霰弹、激光、爆炸、聊天、投票、旁观与返回游戏。
