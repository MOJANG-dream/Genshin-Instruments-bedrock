# 原神乐器 · 基岩版

中文 | [English](README.md)

![七种乐器](docs/preview/instruments.png)

[原神乐器](https://github.com/StavWasPlayZ/Genshin-Instruments) 的基岩版移植，以原生模组形式运行在
[LeviLamina](https://levimc.org/LeviLamina/) 上。

支持 7 种乐器、与 Java 版一致的 3 × 7 共 21 键网格、半音移调、鼠标滑奏、按住键持续发声，以及多人
共享演奏。声音走原版 `PlaySoundPacket` 与包内 `sound_definitions.json`，不需要额外装任何东西。
LeviLamina 会直接从模组目录挂载随包附带的资源包与行为包，所以物品、贴图和合成配方开箱即用，
游戏里不需要手动启用任何包。

| | |
| --- | --- |
| ![界面](docs/preview/board.png) | **界面**<br>`V` 打开，`B` 切换乐器，打开时按 `Tab` 也能换。键位与 Java 版一致：左列 `Z X C V B N M`、中列 `A S D F G H J`、右列 `Q W E R T Y U`，左侧是三段谱号。面板半透明，演奏时还能看见世界和 HUD。<br><br>两种鼓有自己的排布：2 × 4 的金贝鼓和 2 × 2 的盛世豪鼓，位置都比普通乐器更低，与 Java 版一致。 |

## 乐器

| id | 名称 | samples |
| --- | --- | --- |
| `windsong_lyre` | 风物之诗琴 | 21 |
| `floral_zither` | 镜花之琴 | 21 |
| `vintage_lyre` | 老旧的诗琴 | 21 |
| `glorious_drum` | 荒泷·盛世豪鼓 | don / ka |
| `nightwind_horn` | 晚风圆号 | 14 |
| `ukulele` | 悠可琴 | 21 |
| `djem_djem_drum` | 金贝鼓 | 8 |

七种乐器都能在工作台合成，配方照搬 Java 版（琴类用线与木板，鼓用铁与皮革等）。物品名、界面与
配方书都跟随游戏语言：中文游戏显示中文，其余语言显示英文，由包内 `texts/en_US.lang` 与
`texts/zh_CN.lang` 提供。

## 操作

- `V` 打开默认乐器，`B` 切换乐器（都可在 `config.json` 里改键）
- 右键乐器物品也能打开同一个界面
- 网格键位：左列 `Z X C V B N M`、中列 `A S D F G H J`、右列 `Q W E R T Y U`
- `Shift` / `Alt` 实时移调八度，`Tab` 换乐器，`Esc` 关闭
- 左键点键，按住拖动可滑奏；按住弦乐、管乐的键会持续发声

## 安装

1. `lip install github.com/MOJANG-dream/Genshin-Instruments-bedrock`，或把 release 解压到
   `mods\genshin-instruments\`（服务器放 `plugins\genshin-instruments\`）
2. 启动游戏即可——资源包、行为包与配方都由 LeviLamina 从模组目录挂载，无需手动选包

客户端版本需要 LeviLamina `>26.60.6 <26.61.0`；服务端版本适用于 `26.60.*`。

## 构建

推送会触发 [`.github/workflows/build.yml`](.github/workflows/build.yml)：浅克隆上游 Java 仓库
（采样音频与图标是 GPL-3.0 资产，不放进本仓库），用 `tools/build_packs.py` 生成资源包与行为包，
再在 `windows-latest` 上用 xmake 与 LLVM 构建 `client` 与 `server`。产物在对应运行的 **Artifacts** 里。

本地构建需要 VS2022、Windows SDK、xmake 与 LLVM（clang-cl）：

```powershell
git clone --depth 1 https://github.com/StavWasPlayZ/Genshin-Instruments.git upstream
python tools\build_packs.py upstream
xmake f -c -y --target_type=client
xmake -y
```

产物位于 `bin\genshin-instruments\`：`genshin-instruments.dll`、`manifest.json`、
`packs\RP\genshin_instruments\` 与 `packs\BP\genshin_instruments\`。

## 配置

`config/config.json`，首次启动时写入：

| 键 | 默认值 | 含义 |
| --- | --- | --- |
| `openKey` | `86`（`V`） | 打开乐器界面的按键码 |
| `cycleKey` | `66`（`B`） | 切换乐器的按键码 |
| `defaultInstrument` | `windsong_lyre` | `V` 默认打开的乐器 |
| `playLocally` | `true` | 本机直接播放（零延迟） |
| `relayToNearby` | `true` | 转发给附近玩家 |
| `relayToSelf` | `false` | 也转发回自己（双声） |
| `relayRadius` | `32` | 转发半径（格） |
| `useStereo` | `false` | 优先使用立体声采样 |
| `showKeyLabels` | `true` | 在格子上绘制键位字母 |
| `showBackground` | `true` | 绘制面板背景 |
| `transposeOctaves` | `0` | 全局移调（-2..2） |
| `enableDebugLog` | `false` | 输出 `[gi]` 调试日志 |

## 协议

| 包 | 方向 | 用途 |
| --- | --- | --- |
| `HelloPacket` | C→S | 客户端声明支持自定义包 |
| `OpenInstrumentPacket` | S→C | 打开界面（乐器 id + 移调） |
| `PlayNotePacket` | C→S | 上报一次按键 |
| `CloseInstrumentPacket` | C→S | 关闭界面 |

## 致谢

- [Genshin Instruments](https://github.com/StavWasPlayZ/Genshin-Instruments)（StavWasPlayZ，GPL-3.0）：
  原版模组及其采样、图标与配方
- [LeviLamina](https://levimc.org/LeviLamina/) 与 [lip](https://levimc.org/lip/)：本项目依赖的
  模组加载器与包管理器

与原版一致，采用 GPL-3.0 许可。
