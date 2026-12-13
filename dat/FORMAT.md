# Conflict: Vietnam `.dat` 资源包

结构由 `mission01.dat`（52,736,649 字节，3563 条索引）对照现有 `pivotal_tools` 解析器和 `Vietnam.exe` 中的 `CFileCache2` / `.EVO` 加载字符串核对。数值均为小端。

## 包索引

从文件偏移 0 起，每条 12 字节：

| 偏移 | 类型 | 含义 |
| --- | --- | --- |
| 0 | `u32` | `name_hash`，游戏目录用来查找文件的 32 位编号 |
| 4 | `u32` | 载荷在包内的绝对偏移 |
| 8 | `u32` | 载荷字节数 |

`name_hash == 0` 且偏移、大小也为 0 时，索引结束。第一条载荷固定从 `0xC000` 开始，索引结束到该偏移之间是填充。各载荷首尾相接，最后一条的末尾等于文件大小。

同一个 `name_hash` 可以出现多次。在 `mission01.dat` 里，212 组重复项中 207 组载荷完全相同，是同一资源的第二份索引。提取时按哈希只写一次。

包内没有保存原始路径。`Vietnam.exe` 的目录代码用宽字符串比较文件名，标准 CRC32、FNV-1a、djb2 都对不上这些哈希。能命名的文件使用载荷里的真实名称；没有内部名称时用 8 位十六进制哈希。若提供 `hash|filename` 对照表，对照表优先。

## 载荷类型

`mission01.dat` 的分布：

| 数量 | 识别 | 扩展名 | 内容 |
| --- | --- | --- | --- |
| 525 | `EOBJ` | `.evo` | 三维模型，头部有唯一模型名 |
| 414 | `DDS ` | `.dds` | 纹理，DXT1 304、DXT3 50、DXT5 50、未压缩 10 |
| 1 | `BM` | `.bmp` | 24 位位图纹理 |
| 1 | `imgf` | `.img` | 精灵页描述，名称 `MPD_M01_opt0` |
| 2160 + 4 | 类型 4 / 类型 3 | `.skel` | 骨骼。类型 4 含骨骼动画曲线 |
| 6 | 类型 1 且记录以 `.kan` 结尾 | `.kan` | 动画剪辑库 |
| 422 | 类型 2 | `.anim` | 变换曲线，无内部名称 |
| 1 | 以 `.loc` 名单开头 | `.loc` | 本地化 UTF-16 字符串表 |
| 若干 | 高比例可打印字符 | `.txt` | 环境、贴花、任务脚本、效果 |
| 其余 | — | `.bin` | 未归类二进制，仍按索引整段抽出 |

### 模型 `EOBJ` / `.evo`

`Vietnam.exe` 把缺 `TEXL` 或 `MATL` 段报告为 `.EVO file`。

```
0x00  char[4]  "EOBJ"
0x04  u16      64          版本/头标记，mission01 中恒为 64
0x06  u16      3
0x08  char[64] 模型名，以 0 结尾，例如 MPD_GIBLET_MEAT_01
0x48  ...      0xCC 填充，后接分块目录
```

分块以 4 字节标签识别：`TEXL` 贴图名，`MATL` 材质，`BBOX` 包围盒，`BSPH` 包围球，`VBUF` 顶点，`FACE` 面，`SKEL` / `BONE` 蒙皮骨骼，以及 `NOBSP`、`AVBO`、`VSTP`、`VBPL`、`BSPT`。525 个模型名互不重复。贴图名写在 `TEXL` 里，例如 `_MPD_Pain01`，对应包内单独的 DDS 条目，但 DDS 自身不带文件名。

### 纹理

DDS 是标准头：`DDS `、宽高、FourCC（`DXT1` / `DXT3` / `DXT5`）。BMP 是标准 `BM`。`imgf` 头：

```
0x00  char[4]  "imgf"
0x04  u16      版本，mission01 中为 2
0x06  u16      精灵数
0x08  u16      色深，24
0x0A  u16      标志
0x0C  char[]   页面名，例如 MPD_M01_opt0
```

### 骨骼

```
0x00  u32      3 = 骨骼绑定，4 = 带曲线的骨骼动画
0x04  u32      0x50，名字字段长度
0x08  char[64] 骨架名；mission01 中均为 NoName
0x48  u32      0x2C60D7EB，骨架标记
0x4C  u32      后续记录数
```

骨骼名在记录内，例如 `Jaw`、`BIP01 JAW`、`Mouth`、`BONE_MOUTH`、`EyeLids`、`BONE_EYELIDS`。类型 4 共 2160 条，是角色动作曲线，不是地图网格。

### 动画 `.kan`

```
0x00  u32      1
0x04  u32      剪辑数
0x08  重复 66 字节记录
        0x00  u16
        0x02  char[64]  剪辑名，例如 01Arnold-12.kan
```

类型 2 是另一组变换曲线：`u32` 类型 2、`u32` 关键帧数，后面是浮点。没有嵌入名称。

### 本地化表

与已有 `string_table` 解析一致：

```
u32 0
u32 文件名数量
重复: u32 长度 + 名称字节，例如 GenStrs.loc、M01Strs.loc
u32 字符串数
u32 语言块数
u32[语言块数] 块偏移
每个块: u32 语言标记，然后 字符串数 个 (u32 id, u32 偏移)，文本为 UTF-16LE
```

### 地图与场景文本

关卡几何在 `EOBJ` 模型里，名称以 `MPD_M01_` 开头，例如 `MPD_M01_OUTERCOMP_01A_MOUND_01`、`MPD_M01_IC_CORRIDOR_01`。场景摆放在文本载荷里：

- `Version 150` 开头的环境文件列出实例名、模型名、`NOTEXTURE` 和坐标。
- `MISSION_SCRIPT_INFO` / `VERSION 12` 是任务脚本。
- `REFX_DOT3_BUMP` 引用角色和法线贴图名。

## 提取

在 `dat` 目录执行。测试只用 `mission01.dat`：

```
py -3 extract_dat.py I:\ConflictVietnam\mission01.dat -o I:\ConflictVietnam\dat\mission01
```

输出按 `model`、`texture`、`skeleton`、`animation`、`text`、`material`、`bin` 分目录。`manifest.txt` 和 `manifest.json` 保存每条索引的哈希、偏移、大小和输出路径。
