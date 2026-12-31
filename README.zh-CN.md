<h1 align="center"><img src="icons/tee3d.png" width="44" alt=""> Tee3D</h1>

<p align="center">
  <a href="README.md">English</a> · <strong>简体中文</strong>
</p>

<p align="center">
  <strong>如果 Teeworlds 多了一个维度，打起来会是什么感觉？</strong><br>
  二段跳跃过 DM1 的浮岛，出钩把对手从半空拽回来，再补一锤。
</p>

<p align="center">
  <a href="#play-on-windows"><strong>下载游戏</strong></a> ·
  <a href="media/gameplay.mp4?raw=true"><strong>看 17 秒实机演示</strong></a> ·
  <a href="docs/guide.zh-CN.md#hosting">搭建房间</a> ·
  <a href="docs/guide.zh-CN.md#building-from-source">从源码构建</a>
</p>

[![DM1 的浮岛上，手持木锤的 Tee 正对着四名出钩的对手](media/tee3d.png)](media/gameplay.mp4)

**Tee3D** 是一款受 [Teeworlds](https://www.teeworlds.com/) 启发的独立 3D 对战游戏。你可以离线找四个固定靶练手，也可以和朋友一起加入最多 **8 人**的房间。Tee3D 使用独立的联机协议，只能加入 Tee3D 服务器，不能直连 Teeworlds 或 DDNet 服务器。

<a id="play-on-windows" name="play-on-windows"></a>

## 下载与运行

1. 登录 GitHub，打开 [`main` 分支最近一次成功的构建](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml?query=branch%3Amain+status%3Asuccess)，在 **Artifacts** 下下载 **`Tee3D-Win64.zip`**。构建包保留 14 天。[找不到下载？可以自行编译。](docs/guide.zh-CN.md#building-from-source)
2. 在 Windows 10 / 11（x64）上**完整解压**，运行 `tee3d.exe`，保留同目录的 `resources/` 文件夹。
3. 取个昵称，点 **进入游戏**。你会先进入离线 DM1，出生时有木锤和手枪。去两侧的浮岛找霰弹枪和榴弹炮。想练激光反弹，可以投票换到 **Baseplate**。

**想和朋友联机？** 按 **Esc → 服务器列表** 浏览公开房间，新安装无需配置。也可以[切换列表服](docs/guide.zh-CN.md#server-browser)，或按 **Esc → 游戏**，在 **服务器地址** 填入房主提供的 `IPv4:端口`，按 **Enter** 直连。

**自己开房？** 同一个包里双击 `tee3d-server.exe`，保持窗口打开。默认配置已放在 `server.cfg`。本机按 F1 输入 `connect 127.0.0.1:21451`，核对指纹后连接。[开服说明](docs/guide.zh-CN.md#hosting)

**Linux 玩家**：完整解压 `Tee3D-Linux-x64.tar.gz`，在解压目录执行 `./tee3d`。需要 OpenGL 4.2 和中文字体。[依赖与源码构建](docs/guide.zh-CN.md#linux-client)

## 基本操作

| 想做什么 | 怎么操作 |
| :--- | :--- |
| 移动和二段跳 | **W A S D** 移动，按 **空格** 起跳，在空中再按一次 |
| 瞄准、攻击和出钩 | 移动鼠标瞄准，**左键**攻击，**按住右键**出钩 |
| 切换武器 | **1–5** 或鼠标滚轮 |
| Ninja（第 6 槽） | DM1 拾刀后自动换上忍者装，单击**左键**拔刀并沿准星冲刺。15 秒后恢复原皮肤和武器。 |
| 切换视角 | **F5** 第一人称，**F6** 右肩，**F7** 正面看自己；再按一次回到第三人称 |
| 聊天、表情和战况 | **T** 聊天，按住 **Shift** 选表情，**Tab** 看战况 |
| 投票 | **F3** 赞成，**F4** 反对 |

**看看脚底。** 双脚变黑，说明二段跳已经用掉了。快掉下去时，不妨先往平台边缘甩一钩，落地后就能再次二段跳。

| DM1 · 在浮岛之间找一条近路 | Baseplate · 试着让激光从地面反弹命中 |
| :---: | :---: |
| ![DM1 中央桥和上下错落的浮岛](media/dm1.png) | ![激光在训练场地面反弹后命中目标](media/laser.png) |

## 玩家与服主指南

[![CI](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/hoamwtVoment/Tee3D/actions/workflows/ci.yml)

- **客户端** — [完整操作与旁观](docs/guide.zh-CN.md#controls) · [客户端配置](client/client.cfg.example) · [F1 和 F2 控制台](docs/guide.zh-CN.md#consoles)
- **服务端** — [开服与证书配置](docs/guide.zh-CN.md#hosting) · [服务端配置](server/server.cfg.example) · [房间管理与物理调节](docs/guide.zh-CN.md#administration-and-tuning)
- **开发** — [C++20 编译与测试](docs/guide.zh-CN.md#building-from-source) · [联机协议](docs/guide.zh-CN.md#networking) · [渲染性能对照](docs/guide.zh-CN.md#rendering-benchmark)

### Ninslash

Windows 客户端在「设置 → 切换到 Ninslash 模式」中确认后会结束当前对局。要返回，请在设置中选择「切换到 Tee3D 主线」。也可用 `tee3d.exe --classic` 忽略上次选择。可选资源加载失败时自动返回主线。模式切换不改变主线 Ninja 武器规则。

两种模式共用玩家名、音量、镜头和灵敏度设置，分别记住服务器地址。Ninslash 有独立的换装、背包（I）、武器库（F9）、种子地图和机器人，菜单目前以中文为主。

联机需要独立的 Linux 服务端，与主线协议不通用。在 Linux 合包目录运行 `./tee3d-ninslash-server --port 21454`，Windows 的 Ninslash 客户端连接同一端口。默认端口为 21451，同时开主线服时请另选端口。首次运行会在 `./ninslash/` 生成独立凭据，请保存交互终端仅显示一次的 RCON 密码。第一次连接时请与房主核对完整的 SHA-256 指纹。要沿用旧 Ninslash 服的凭据，请用 `--state-dir 路径` 指向原目录。

## 社区与鸣谢

[反馈问题](https://github.com/hoamwtVoment/Tee3D/issues) · [参与贡献](https://github.com/hoamwtVoment/Tee3D/pulls) · **QQ 交流群** 698247601 · **作者 QQ** 3592165443

| 贡献者 | 分工与贡献 |
| :--- | :--- |
| [hoamwtvoment](https://github.com/hoamwtVoment) | 项目创始人、开发者 |
| [100123](https://github.com/1001230021)、[101024](https://github.com/101024awa)、[kghlkjo（kg）](https://github.com/kghlk)、假分身 | 游戏测试 |
| [bau](https://github.com/bauy4u) | 游戏测试、玩法开发，加入 DDRace 和锤飞 |
| ffs（[CometOnOrbit](https://github.com/CometOnOrbit) / [ST-Chara](https://github.com/ST-Chara)） | 在 Teeworlds 社区推广 Tee3D，贡献 [Ninslash 原型、3D 开始菜单和种子地图](https://github.com/hoamwtVoment/Tee3D/pull/2) |

**AI 辅助开发**：GPT-6.3 Astra。

感谢 Teeworlds 和 [DDNet](https://ddnet.org/) 社区。游戏素材的来源和署名见[贴图说明](resources/README.md)与[音效说明](resources/audio/README.md)。

<details>
<summary>这是为什么？。</summary>

<a href="media/but-why.png"><img src="media/but-why.png" width="480" alt="QQ群里的复读现场：这是为什么？。"></a>

</details>
