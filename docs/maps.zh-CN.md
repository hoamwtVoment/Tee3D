# Tee3D 地图：编辑工程，运行二进制

游戏和房间只安装 `resources/maps/*.map`。新地图是小端 **DATA v4** 容器，使用 Tee3D 的 **T3DM/1** 三维图层。参考的是 DDNet 的 [DataFile 索引](https://github.com/ddnet/ddnet/blob/176fc2f9ab85ace703c6ec10da0249b01995ba94/src/engine/shared/datafile.cpp) 和 [组、层、版本](https://github.com/ddnet/ddnet/blob/176fc2f9ab85ace703c6ec10da0249b01995ba94/src/game/mapitems.h) 设计。不是二维游戏图层，不能直接把 DDNet 的地图放进游戏，也不能用原版编辑器覆盖保存。

## 做一张新地图

1. 复制 [Courtyard 工程](../tests/fixtures/maps/courtyard.json)，设置未占用的编号（2–255）和名称（1–12 个 ASCII 字母、数字、`_ - .` 中的字符，至少一个字母）。编号和名称分别唯一，名称不区分大小写。0 和 1 留给 [Baseplate](../maps/baseplate.json) 和 [DM1](../maps/dm1.json)。
2. 在工程中编辑 `groups` 和 `layers`。坐标为 X、Y、Z，Y 向上。地形使用最小角与最大角，不是中心与尺寸。允许非整格。下面两块平台可以在同一 BOX3 层，也可以分属两个不同的层：

```json
{"id": 2, "group": 0, "type": "BOX3", "version": 1, "records": [
  {"min": [-18, -2, -14], "max": [18, 0, 14]},
  {"min": [-15, 0, -11], "max": [-7, 2.5, -5]}
]}
```

3. 在仓库根目录运行（Python 3.9+，只用标准库；下例直接用教学图）：

```powershell
python tools/maptool.py pack tests/fixtures/maps/courtyard.json build/courtyard.map
python tools/maptool.py inspect build/courtyard.map
.\build\Release\tee3d-mapcheck.exe build/courtyard.map
python tools/maptool.py unpack build/courtyard.map build/editable.json
```

Linux 运行对应构建目录下的 `tee3d-mapcheck`。打包器处理结构、字段和校验；**最后要跑 mapcheck**，它与游戏共用解码和场景检查，能查出悬空、卡墙、落点重叠和地形超预算。解包会展开 float32 的十进制表示，重新打包的字节应完全相同。

4. 将验证后的同一份二进制复制到客户端和房间**可执行文件旁**的 `resources/maps/`，重启后用换图投票、F2 `map Courtyard` 或 `sv_map Courtyard` 选择。目录只扫描第一层小写 `.map` 普通文件，最多 256 张；不要在其中放同编号备份。缺图或校验值不同会拒绝进入。无需改代码或重编译。
5. 改内置地图时同时提交工程和二进制。运行 `ctest --test-dir build -C Release -R map_format --output-on-failure` 检查它们是否同步。旧 T3MAP 1 自制图仍可读取；旧工具 `map_checksum.py` 仅供旧图使用。新图不需要手填校验值。旧客户端无法读取新图，更新客户端和房间时要同时更新地图。

## 图层约定

每个组有独立编号和名称（1–16 字节 UTF-8）。层有唯一编号、所属组、四字节类型、版本和记录。编号范围 0–65535。按层编号从小到大处理，同类层依次合并，限制按全图累计。组用于组织工程，不变换坐标。所有方向角以弧度表示。

| 类型 | 字段（按二进制顺序） | 全图限制 |
| --- | --- | --- |
| SPAW | position XYZ、yaw、pitch | 一个主出生点 |
| LAND | xz，自动落到最高表面 | 7 个，依次对应 2–8 号位 |
| BOX3 | min XYZ、max XYZ | 64 个；除 Baseplate 必须有地形 |
| BOTS | position XYZ、color、weapon、yaw | 4 个；颜色 0/1，不能持 Ninja |
| PICK | position XYZ、weapon、kind | 64 个；weapon / health / armor |
| DECO | position XYZ、kind、axis、scale | 128 个；tree / fence / shrub |

- 武器：hammer、gun、shotgun、grenade、laser、ninja，依次编码 0–5。Ninja 只可用作武器拾取，首次和刷新均等待 90 秒。生命和护甲的 weapon 惯例填 gun。
- 装饰位置的 Y 是向下找地面的起始高度。灌木轴填 none，树和栅栏填 X、-X、Z 或 -Z；缩放 0.1–4。
- 半宽和半深各 1–198，坐标 X/Z ±256、Y ±128。角色净空半径 0.86、高 1.90；拾取物半径 0.4、高 1.5。出生点和拾取物脚底须落在支撑面上。所有盒子的向上取整宽度乘向上取整深度之和不超过 32768。

## 扩展与兼容

[DataFile.cpp](../shared/map/DataFile.cpp) 只管容器目录、偏移、边界和唯一键；[MapLoader.cpp](../shared/map/MapLoader.cpp) 通过图层解码表构建临时场景，验证后才交给 [Arena.cpp](../shared/Arena.cpp) 目录。碰撞、渲染和网络都不解析地图字节。旧文本兼容在单独的 Legacy.cpp 中。

- 使用 DATA v4 的纯 item 子集（无 raw 数据块），最大 64 KiB、512 个 item。按 (type, id) 严格递增。header 为 DATA 和 8 个 uint32：4、文件长度减 16、同值、类型数、item 数、0、item 区字节数、0。随后为类型表、相对 item 区的偏移表、item 区。每个 item 头为 type<<16 | id 和 payload 字节数。
- 0x3300/0：T3DM、版本、校验值、地图 ID、半宽、半深、12 字节地图名。校验为全文件 FNV-1a 32，校验字段自身按 4 个零计算，用于发现文件差异。
- 0x3301：版本和 16 字节组名。0x3302：组 ID、四字节 tag、记录版本、flags、记录数、紧排记录。名称右补零，坐标、角度、缩放为 float32，编号及枚举为 uint32。字段顺序与枚举表见 [maptool.py](../tools/maptool.py)。
- 新增类型时注册独立解码器与工具字段表，补往返和非法数据测试。未知必需图层拒绝加载；纯编辑信息可设 `optional: true`（flags=1），旧游戏忽略，工具用 `count` 和 `hex` 无损保留。例如 `{"id":30,"group":0,"type":"NOTE","version":1,"optional":true,"count":1,"hex":"01020304"}`。已知层的未知版本一律拒绝，不能因为标为可选就绕过碰撞或出生点校验。
