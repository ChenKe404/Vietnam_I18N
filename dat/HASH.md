# 文件名哈希对照

`hash.map` 把 `.dat` 索引里的 `name_hash` 还原成游戏查找时使用的文件名。生成脚本是 `make_hash_map.py`，提取时由 `extract_dat.py --hash-map` 读取。包结构见 `FORMAT.md`。

一条名字只有在它的哈希正好命中某个包的索引项时才写入对照表。大小写会被哈希折叠，所以对照表保留加载器实际拼接的写法。

## 哈希

实现在 `Vietnam.exe` `0x52D1F7`，目录查找经 `0x455D18` 进入。标准 CRC32、FNV-1a、djb2 都对不上索引。

```
state = 1
对每个字节：
    'A'..'Z' 加 0x20（只折叠 ASCII）
    每个比特从低位开始送入
    feedback = input_bit XOR state[0] XOR state[1] XOR state[21] XOR state[31]
    state = (state << 1) | feedback
```

因此 `Mission01.si` 和 `mission01.si` 是同一个哈希。对照表使用包名本身的大小写（`Mission01`），以及可执行文件 `strcat` 时的后缀大小写（`.BLF`、`.dyn`、`CSkins_` 的角色字母）。

地址换算：镜像基址 `0x400000`。`.text` 文件偏移加 `0x400C00` 才是虚拟地址，不能直接加镜像基址。

## 对照表

`hash.map` 每行：

```
hash|filename
```

`hash` 是 8 位大写十六进制。`filename` 取最后一个斜杠或反斜杠之后的名字。`#` 开头是注释，`#` 之后的文字是碰撞说明。

重建必须同时扫越南和全球风暴，漏掉一边会把表从约 3.2 万条缩到约 1.5 万条：

```
py -3 make_hash_map.py --game I:\ConflictVietnam --game I:\ConflictGlobalStorm --dat I:\ConflictVietnam --dat I:\ConflictGlobalStorm -o hash.map
```

最近一次重建写入 32469 条。其中载荷内嵌名字 14589 条，包名和结构名 14848 条。多出来的是按索引过滤后的 `STEM_BUMP.dds`。静态字符串扫描会带进单个字母和标点，它们不是资源文件名。

测试提取只用 `mission01.dat`。重新提取不会删掉上一次留下的 `HASH_HASH.ext`。只有 `manifest.json` 不再引用的旧副本才可以删。

## 已核对的名字

这些规则已经写进 `make_hash_map.py`，并且哈希命中了包索引。

| 来源 | 存储名 | 说明 |
| --- | --- | --- |
| `EOBJ` +12 | `<模型名>.evo` | 缺后缀时补 `.evo` |
| `EOBJ` 的 `TEXL` | `<贴图名>.dds` | 跳过字面量 `default`；这是颜色贴图名，不是未命名 DDS 的名字 |
| `imgf` +12 | `<页面名>.dds` | 精灵页描述自身（`.img`）不由这个哈希命名 |
| 物理文本 `Geometry = MODEL` | `MODEL.phy` | `0x571D80` 拼接 `.phy`（字符串 `0x6BBEB0`），唯一调用方 `0x573A02` |
| 关卡包名 `MissionNN` | `MissionNN.fas` / `.hmp` / `.oct` / `.rfx` / `.si` / `.BLF` | 见下节 |
| `CFXManager::LoadAll` | `<shader>.fxo` | 格式串 `"%s%s.fxo"`，目录前缀为空。词干在 `FXEffects.cpp` 旁 |
| `MPD.cpp` | `CSkins_SAS_R.txt` 等 8 个 | `"CSkins_"` + `SAS_`/`US_` + `R`/`S`/`H`/`C` + `".txt"`。`RU_`、`IR_` 未命中 |
| `CLocale` | `Default.BLF` | 关卡指针为空时的回退名 |
| `CDynamicDataManager` | `<模型名>.dyn` | 只保留哈希命中索引的模型，不对每个模型都发名字 |

### 关卡文件

关卡加载器用包名做词干：

- `%s.FAS`：载入条统计（`"Loading Bar"`）
- `%s.hmp`：压缩高度图
- `.oct`：八叉树（`"OCTREE"`）
- `%s.rfx`：EnvEdit 渲染效果文本
- `.si`：`LoadEnvironment` 在 `CLevelInformation::ReadMissionScriptInfo` 之前拼接
- `.BLF`：`CLocale` 构建函数 `0x56C3F0` 拼接，字符串在 `0x6BBC58`

`mission01.dat` 中已对上：

| 哈希 | 文件 |
| --- | --- |
| `0B5AC6CC` | `Mission01.si` |
| `5A10FADC` | `Mission01.BLF` |
| `CA839E64` | `Default.BLF` |
| `8FCF0600` | `DamagedFol.txt` |

`DamagedFol_8FCF0600.txt` 是旧提取留下的副本，正式名是 `DamagedFol.txt`。

### `.dyn`

`0x597F80` 复制物体模型名并拼接 `.dyn`（字符串文件偏移 `0x2BB288`，虚拟地址 `0x6BB688`）。调用方是 `0x598725`（来自 `0x5973B0`）和 `0x5988C6`（来自 `0x597D60`）。日志串是 `"CDynamicDataManager %s.dyn"`。

直升机旋翼表 `"11 "` 就是这些 `.dyn`，不是另一种扩展名。物理关键字 `"Rotor"`（`0x6BC03C`）是 `.phy` 里的段名，不是文件名。

命中索引的 12 个：

| 哈希 | 文件 |
| --- | --- |
| `BB7500F3` | `MPD_UH1D_101ST_HUEY.dyn` |
| `6518CC03` | `MPD_UH1D_AIRCAV_HUEY.dyn` |
| `4D7D3849` | `MPD_UH1D_MEDEVAC_HUEY.dyn` |
| `E736ACBA` | `MPD_COBRAHELICOPTER.dyn` |
| `544AD4E6` | `MPD_CHINOOKHELICOPTER.dyn` |
| `00EA5C80` | `MPD_PATROL_BOAT.dyn` |
| `2F76B292` | `MPD_GUN_BOAT.dyn` |
| `63427012` | `MPD_SAMPAN.dyn` |
| `6BC4C578` | `MPD_SAMPAN_SMALL.dyn` |
| `C9D1FA48` | `MPD_SAMPAN_1MAN.dyn` |
| `E544D461` | `MPD_SAMPAN_ENGINE.dyn` |
| `E6CC9C78` | `MPD_PHANTOM_F4.dyn` |

对每个模型都发 `.dyn` 会把对照表虚增到 43811 条。那一版已经被按索引过滤的重建覆盖。

### `_BUMP.dds`

`Vehicles.rfx` 和 `MPD_Characters.rfx` 把法线页写成 `NORMAL_MAP "STEM_BUMP"`，旁边的颜色页是 `BASE_MAP "STEM"`。目录里存的是 `STEM_BUMP.dds`。哈希不区分大小写，效果文件用的是大写 `_BUMP`。

只保留两类都在索引里的名字：颜色页 `STEM.dds` 已经是索引项，并且 `STEM_BUMP.dds` 也命中索引。这样不会给每个贴图词干都造一个法线名。命中的项都是尚未命名的 DDS。截图里对上的 11 个：

| 哈希 | 文件 |
| --- | --- |
| `0E97B89C` | `MPD_US_Poncho_BUMP.dds` |
| `0EC32903` | `MPD_105_Howitzer_01_BUMP.dds` |
| `3AC04ADC` | `MPD_GazJeep_Map_02_BUMP.dds` |
| `3CAE95CE` | `MPD_Junk_03_BUMP.dds` |
| `3D43048D` | `MPD_PatrolBoat01_BUMP.dds` |
| `4A094B90` | `MPD_AAGun_Page02_BUMP.dds` |
| `5A2F11CE` | `MPD_Hawk_Radar_BUMP.dds` |
| `6B9B84FE` | `MPD_M50_Ontos_T02_BUMP.dds` |
| `8D40017E` | `MPD_APC_Page02_BUMP.dds` |
| `9A2E25CB` | `MPD_GazJeep_Wheel_BUMP.dds` |
| `9B4A5C44` | `MPD_DeuceTruck_01_BUMP.dds` |

`_nrm`、`_nrm.dds` 对未命名索引没有命中。`0x5B2CE0` 处读到的 4 字节不是 `_nrm`，那个文件偏移不在字符串段里。

## 贴图：尚未命名

`TEXL` 里的颜色贴图名已经能对上一部分 DDS。效果文件里写成 `STEM_BUMP` 的法线页，已经按上一节写进对照表。截图里其余仍是哈希名的，是索引里没有内嵌名字、也没有 `_BUMP` 命中的 DDS。

### 法线名的拼接

`CTextureManager::LoadTexture` 在 `0x524BF0`。它经哈希 `0x44FE6DF6` 被调用，内部再调目录查找 `0x5B29A0`、`0x5B3270` 和 `0x5B7FA0`。

`0x5B2CE0` 从参数 `+0x1C` 复制贴图记录名，再拼接虚拟地址 `0x7BF450`（文件偏移 `0x3BE050`）处的 C 字符串。那 4 个字节是 `5F 6E 72 6D`，即 `_nrm`，没有扩展名。字符串不在 `.rdata`，而在可写段。这是目前最强的法线后缀线索。

`<颜色词干>_nrm` 和 `<颜色词干>_nrm.dds` 还没有拿去对未命名索引做过哈希。在命中之前不能把相邻 DDS 记成这个名字。

另一条贴图路径在 `0x524990` 附近，用 `"%s%d"` 再拼接虚拟地址 `0x6F54C4`（文件偏移 `0x2F48C4`）处的 6 字节字符串。那 6 个字节还没有读出。

### 和颜色贴图像邻的未命名项

模型的 `TEXL` 顺序里，颜色贴图索引项后面几个条目内常有一张未命名 DDS。下面是 `mission01.dat` 里看到的相邻关系，只说明它们是法线候选，不证明文件名：

| 颜色贴图 | 颜色哈希 | 相邻未命名哈希 | 相邻项大小 |
| --- | --- | --- | --- |
| `DIRT_PATH_EDGE_LGE.DDS` | `7A006E3D` | `13A0EC29` | 349768 |
| `DIRT_PATH_CENTRE_LGE.DDS` | `C7959AA6` | `5CCE1AF2` | — |
| `JUNGLE_GRASS_GROUND_01.DDS` | `77426CF0` | `8C2F3705` | — |
| `JUNGLE_GRASS_GROUND_02` | — | `89DA8ACD` | — |
| `MPD_GROUND_JUNGLE02` | — | `1F7DBD68` | — |

沙地、泥地、岩石、悬崖也有同样的相邻排布。

`mission01` 提取目录里，粉色半透明、且仍未命名的 DDS：

- DXT5：`0DD8C256`（512×512）、`13A0EC29`（512×512）、`1F7DBD68`（256×256）、`5CCE1AF2`（512×512）、`6353FFA0`（256×256）、`89DA8ACD`（256×256）、`8C2F3705`（256×256）、`8F0363F8`（256×256）、`9415611E`（512×256）、`A3BF3386`（256×256）、`AAAF14BD`（512×512）、`B086F7D2`（512×256）、`C7D42E2B`（256×256）、`CC211AF6`（256×256）、`CE1A36E8`（512×256）
- A8R8G8B8，32×32：`4C3BA5B7`、`535019A7`、`5F1C9C6E`、`623111A3`、`A57F283F`、`ACDC2132`、`BCD57BD7`、`D4448EBF`

小的 16 位图不一定是法线：`71C9BBE7`、`72E6F64A`、`8D09B9A9`、`C0A62E92`、`C5896365`、`E9C4BB9E`（16×16、32×16 或 128×32，A1R5G5B5 / R5G6B5）。

### 试过但不命中的后缀

对未命名哈希试过这些形式，没有命中：词干加 `_n`、`_nm`、`_normal`、`_norm`、`_ddn`、`_local`、`_NRM`，再加 `.dds`；扩展名 `.nrm`、`.tex`、`.tga`、`.bmp`、`.png`；以及单独的模型名加 `.dds`。把索引哈希本身当成十六进制文件名也不是游戏的命名方式。`_nrm` 和 `_nrm.dds` 也对未命名索引没有命中。词干加 `_BUMP.dds` 会命中，那一批已经写入对照表。

`Environment.fxo` 和 `TerrainDetail_HeightBlend.fxo` 调用 `LoadTexture(this, "NORMAL_MAP")`。`RenderEffects.rfx` 把 `NORMAL_MAP` 列为纹理槽，并有 `"normal map sampler"` 和寄存器 `s0`–`s7`。`NORMAL_MAP` 是着色器语义，不是文件名。拿 `Mission01.dds` 以及 terrain、water、detail 词干去哈希，也没有打中未命名项。

### 地形页

另有几组未命名 DDS 共享 16 字节头前缀，更像生成出来的地形页，而不是 `<词干>_nrm`：

- A1，R5G6B5，512×512 或 1024×1024：`9BA8C85D`、`A1A88564`、`AAE28D70`、`ACD4836E`、`AF6EDB7A`、`BE67C62A`、`BBC5FF13`、`BDFEDE51`、`F4FB4AA8`、`F7B17393`、`F0BC50AE`、`FFD268A6`
- A2，R5G6B5，512×1024：`56C0E5AF`、`5BCA9316`、`5F2EF574`、`5C6DC544`
- A3，A8R8G8B8，128×128：`38B5A7EE`、`3A8E8BD8`、`2E73D8D3`、`2D31E1EF`、`2BD3E7F7`、`287CDEF3`

## 已知未解

这些没有足够证据，不能补名字：

- 装备列表 `1B75111B`
- 55 个过场。数据在 `Data\EMovies\` 加语言目录，格式串是 `"%s%d"`
- `mission01` 的三个未归类二进制：`5AC601D3`、`5AAB81DF`、`5A1D9707`
- `EOBJ` 的 `MATL` 块还没有作为材质文件写出。分类只把 `TEXL` 转到 DDS，把 `imgf` 转到页面名
- 类型 2 动画和骨架名 `NoName` 是载荷里的实际内容，不是缺了目录名

## 提取时的归类

`extract_dat.py` 按载荷魔数分目录：`EOBJ` 到 `model/*.evo`，`DDS ` 到 `texture/*.dds`，`imgf` 到精灵页。以 `u32 0` 开头且含 `.loc` 名字的载荷会被标成 `text/*.loc`；若哈希已对照到 `.BLF`，对照表的后缀覆盖这个扩展名。`Mission01.BLF` 就是这样。
