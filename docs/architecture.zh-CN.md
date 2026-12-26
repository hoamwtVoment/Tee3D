# Tee3D 的组件边界

改通知样式，先看客户端渲染器；改伤害，先看共享模拟；改房间里的权限，先看服务端。这里用两条已接入的路径说明如何扩展主线。原版对照固定在 [Teeworlds 5d68273](https://github.com/teeworlds/teeworlds/tree/5d682733e482950f686663c129adc4b751c8d790/src)，对照的是职责，不是目录结构或网络兼容性。

## 一次击杀如何到达右上角

原版 [CGameClient](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/client/gameclient.cpp#L268-L310) 分开排列渲染组件和输入组件，向组件分发[消息](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/client/gameclient.cpp#L808-L813)和[绘制回调](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/client/gameclient.cpp#L608-L615)。[CInfoMessages](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/client/components/infomessages.cpp#L16-L60) 接收击杀消息，自己保存、[绘制](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/client/components/infomessages.cpp#L183-L211)消息。Tee3D 用显式调用连接各阶段，不要求所有组件继承同一个基类。

1. [SimulationCombat.cpp](../shared/SimulationCombat.cpp) 在死亡判定处记录 [Death](../shared/Death.h)。[Simulation::Step](../shared/Simulation.cpp) 每个模拟步清空上一步事件。不要从两帧血量差推断击杀，重连、重生和插值都可能产生错误提示。
2. **本地**：[App::UpdateInput](../client/Game.cpp) 在模拟后把事件交给 `KillFeed::Local`。**联机**：客户端在 [Transport.cpp](../client/Transport.cpp) 声明 `i kill1`；服务端 [Controller::PublishDeaths](../server/Controller.cpp) 在房间推进后，给已声明支持的玩家排入带序号和当时昵称的 `frag` 通知。[DatagramRoom::Snapshot](../server/DatagramRoom.cpp) 将携带通知的帧留在有序通道。[Network.cpp](../client/Network.cpp) 分发给 `KillFeed::Receive`，不从预测或插值中重复生成。
3. [KillFeed](../client/KillFeed.cpp) 负责解析、去重、容量和过期。[换图](../client/Vote.cpp) 时 `Clear()` 清空显示队列，但保留最近序号；离房时重置整个组件，允许另一个房间从小序号开始。
4. [HUD.cpp](../client/HUD.cpp) 只传入渲染器、比例和是否显示性能信息。[KillFeedRenderer.cpp](../client/KillFeedRenderer.cpp) 处理图标、长名字和排版。调整这些不需要改 [Win32 主循环](../client/main.cpp) 或网络包。无窗口测试只链接状态实现，不需要 D3D。

## 同一条通知如何显示成两种语言

- **本地事件**：共享模拟只记录 `Simulation::Feedback` 和数值。客户端绘制时在 [Localization.cpp](../client/Localization.cpp) 选用译文。不要把玩家输入交给翻译表查找。
- **联机事件**：客户端声明 `i sys1` 和 `i social1` 后，服务端发送 [SystemNotice](../shared/SystemNotice.cpp) 结构化通知，保留事件发生时的名字和投票对象。旧客户端仍收到原有的 `system` 文本。新增事件应在枚举尾部追加，不改变已发布的编号。
- **替换参数**：UI 线程调用 `event.Render(i18n::Format)`。译文可以交换参数顺序，[MessageFormat.h](../shared/MessageFormat.h) 只扫描模板，不会把昵称中的 `{0}` 解释成参数。聊天正文走原有的 `chat` 通道。
- **验证**：`localization` 覆盖译文回退、参数和通知解码，`controller` 对照新旧客户端。在配置好独立证书和测试目录的本地回环房间，从仓库根目录运行 `room_live --language-check`，用两个客户端核对进房、改名、聊天、旁观及投票。该检查不连接公网。

## 给 F1 增加一条图像指令

原版由 [CGameClient 调用各组件的 OnConsoleInit](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/client/gameclient.cpp#L339-L345)。例如 [CEmoticon](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/client/components/emoticon.cpp#L29-L34) 给出名字、参数和回调，[CConsole::Register](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/engine/shared/console.cpp#L950-L972) 保存条目。

Tee3D 的例子是 [RegisterGraphics](../client/GraphicsCommands.cpp) 中的 `fov`。在同一模块加指令只需追加一项 [Command](../client/ConsoleCommands.h)：小写名字、用法、说明、处理函数。用 `Number` 校验范围，参数不合法时返回 `false`，统一输出用法。无参数指令把用法写成名字本身。名字、用法和说明是 `string_view`，应使用静态存储期的文本。

[Console.cpp](../client/Console.cpp) 的 `MakeRegistry` 只在组装时选择模块。帮助、Tab 补全、提示和执行共用同一份表，不要在 `Execute` 加命令名分支。新建整类指令才需声明一个注册函数、在相应作用域调用一次并把新源文件加入 [CMake](../CMakeLists.txt)。这是模块显式注册，不是运行时插件发现。

F1 加入玩家和图像指令；F2 认证后才加入[管理指令](../client/Admin.cpp)。认证输入不进入普通命令表。联机管理行为仍由服务端校验，不能只靠客户端隐藏入口。

## 服务端谁负责规则

原版 [CGameContext::OnTick](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/server/gamecontext.cpp#L538-L555) 推进世界和控制器，[按玩法选择控制器](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/server/gamecontext.cpp#L1618-L1631)。[CCharacter::Die](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/server/entities/character.cpp#L657-L691) 把死亡交给[控制器处理得分](https://github.com/teeworlds/teeworlds/blob/5d682733e482950f686663c129adc4b751c8d790/src/game/server/gamecontroller.cpp#L218-L244)，再发消息。

Tee3D 的 `Controller` **不是**原版玩法控制器的同名替代品。当前主线的边界是：

| 修改内容 | 入口 | 不应放在这里的逻辑 |
| --- | --- | --- |
| 接收连接、读写、调度房间时钟 | [server/main.cpp](../server/main.cpp) | 武器判定、投票规则 |
| 玩家权限、命令、投票、通知与帧头 | [Controller](../server/Controller.cpp) | 逐帧绘制、客户端预测 |
| 多人共享世界、座位视图与快照 | [Room::Tick / Snapshot](../server/Room.cpp) | 平台输入、套接字收发 |
| 移动、碰撞、战斗 | [Simulation](../shared/Simulation.h) | 房间管理、客户端界面 |

`Room::Tick` 为每个在场座位准备视图、调用模拟并写回，只有首个在场座位推进共享世界。改变移动时同时检查 [PredictMovement](../shared/Movement.cpp)；联机最终结果仍由房间决定。当前没有原版那样的多玩法控制器工厂，增加新模式前应先分离模式特有的规则。

## 验证边界

在已启用 `BUILD_TESTING` 的 Windows 构建目录执行：

```powershell
cmake --build build --config Release --parallel 1 --target killfeed_tests console_tests room_tests controller_tests
ctest --test-dir build -C Release -R '^(killfeed|console|room|controller)$' --output-on-failure
```

- [KillFeedTests](../tests/KillFeedTests.cpp)：构造通知检查解析、去重和生命周期，再通过双人 Controller 模拟射击，检查服务端帧头。
- [ConsoleTests](../tests/ConsoleTests.cpp)：经真实输入分发检查补全、F1/F2 隔离、图像参数和重置。
- [RoomTests](../tests/RoomTests.cpp) 与 [ControllerTests](../tests/ControllerTests.cpp)：检查共享时钟、跨玩家伤害、管理权限、投票和预测确认。

这些是离线回归，不证明公网部署状态，也不代替实机画面检查。
