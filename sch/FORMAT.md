# Conflict: Vietnam `.sch` 音频包

PC 版小端。`FrontEnd.sch` 和 `mission01.sch` … `mission14.sch` 都是这种包。

## 文件头

```
00  char magic[4]   "SCH\0"
04  u32  size       后面所有块的总字节数
08  chunks...
```

后期作品（Global Storm）在最前面还有 14 字节 `HDRSND`。本游戏的文件没有这个头。

每个块：

```
00  char magic[4]
04  u32  payload_size
08  payload[payload_size]
```

本游戏出现的魔数：`PFSM`、`PFST`、`IMUS`、`BANK`。

## PFSM：包内音效

没有文件名。游戏用资源 ID 查找，ID 由样本名哈希得到，原名不在包里。

```
00  i32  language      -1 共用；0 English，1 French，2 German，3 Spanish，4 Italian
04  u32  resource_id
08  u32  audio_size
0C  u16  sample_rate   常见 44100，也有 22050 / 11025 一带的值
0E  u8   codec         4 = Pivotal PS-ADPCM
0F  u8   name_size     本游戏恒为 0xCC，表示没有名字
10  audio[audio_size]
```

`audio_size` 等于块长减 16。

## PFST：外部音乐 / 语音流

块里只有描述和路径，音频在外部 `.psf`。

```
00  i32  language
04  u32  resource_id
08  u32  channel_size     共享大文件里的字节偏移；PC 版按路径打开文件时不用它
0C  u16  sample_rate
0E  u16  field_E
10  u16  field_10
12  u8   channels_flag    4
13  u8   name_length
14  u32  field_14         低 16 位为 0xCCCC
18  char name[name_length]  以 NUL 结尾，例如 data\sound\English\CV-M1-GoinUpTheCountry.psf
```

## IMUS：外部互动音乐

```
00  u32  resource_id
04  u8   name_length
05  u8   segment_count
06  u16  0xCCCC
08  char name[name_length]
     之后是一小段分段表，不是音频
```

本游戏里指向 `data\sound\CV-MissionFailure.psf` 和 `CV-MissionSuccess.psf`。

## BANK：事件表，不是音频

前面是 `u16` 事件索引，后面是 44 字节的 `CSoundEventData` 记录（资源 ID、衰减、距离）。提取脚本把它写成 JSON，不当成波形。

## 音频编码

PFSM 和 PSF 单段都是 Pivotal PS-ADPCM：

- 16 字节一帧，单声道
- 第 1 字节：高 4 位滤波器号，低 4 位移位
- 其余 15 字节是 30 个半字节，低半字节在前
- 预测器用浮点 PS-ADPCM 系数，和 vgmstream 的 `coding_PSX_pivotal` 相同
- 立体声 PSF 按 16 字节交错两条单声道帧

外部 `.psf` 有两种：

| 魔数 | 内容 |
| --- | --- |
| `PSF\x81` / `PSF\x01` / `PSF\x80` | 一段音频。`+4` 的低 20 位是块数，高 12 位换算采样率（3763 = 44100） |
| `PSF1` / `PSF\x60` | 分段表。`+4` 是条目数，每条 12 字节：偏移 + 4 个 `u16` 轨道跳转。条目 0 指向表自身，其余条目指向 `PSF\x81` 单段 |

## 提取

```
py -3 sch\extract_sch.py
py -3 sch\extract_sch.py --scan
py -3 sch\extract_sch.py -o sch\out FrontEnd.sch
```

- 有路径的 PFST / IMUS：按包内真实相对路径复制 `.psf`，并解码成同名 `.wav`
- 没有名字的 PFSM：`R<资源ID>[_L<语言>].wav`
- 输出在 `sch/out/<包名>/`
