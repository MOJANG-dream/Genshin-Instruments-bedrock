# Genshin Instruments · Bedrock

[原神乐器 / Genshin-Instruments](https://github.com/StavWasPlayZ/Genshin-Instruments) 的 Bedrock 移植版，
以原生模组（native mod）形式运行在 [LeviLamina](https://levimc.org/LeviLamina/) 上。

A Bedrock Edition port of [Genshin Instruments](https://github.com/StavWasPlayZ/Genshin-Instruments),
running as a native mod on [LeviLamina](https://levimc.org/LeviLamina/).

- 7 种乐器 · 三列 21 键网格 · 半音移调 · 鼠标滑奏 · 多人共享演奏
- 声音走原版 `PlaySoundPacket` 与 `sound_definitions.json`，不依赖第三方客户端

- 7 instruments · 3-column 21-key grid · semitone transposition · mouse glissando · shared multiplayer play
- Sound uses vanilla `PlaySoundPacket` and `sound_definitions.json`; no third-party client needed

---

## 中文

### 乐器

| id | 名称 | 采样 |
| --- | --- | --- |
| `windsong_lyre` | 风物之诗琴 Windsong Lyre | 21 |
| `floral_zither` | 镜花之琴 Floral Zither | 21 |
| `vintage_lyre` | 老旧的诗琴 Vintage Lyre | 21 |
| `glorious_drum` | 荒泷·盛世豪鼓 Arataki's Great and Glorious Drum | don / ka |
| `nightwind_horn` | 晚风圆号 Nightwind Horn | 14 |
| `ukulele` | 悠可琴 Ukulele | 21 |
| `djem_djem_drum` | 金贝鼓 Djem Djem Drum | 8 |

### 操作

- `V` 打开默认乐器界面，`B` 循环切换乐器（可在 `config.json` 改键）
- 手持乐器物品右键同样会打开界面（需要行为包在世界里启用）
- 网格键位：第一列 `Z X C V B N M`、第二列 `A S D F G H J`、第三列 `Q W E R T Y U`
- `Shift` / `Alt` 实时升降八度，`Tab` 切换乐器，`Esc` 关闭
- 鼠标左键点按琴键，按住拖动可滑奏

### 构建

推送即触发 [`.github/workflows/build.yml`](.github/workflows/build.yml)：先 `git clone --depth 1` 上游 Java
仓库（音频采样与图标是 GPL-3.0 素材，不入库），再由 `tools/build_packs.py` 生成资源包 / 行为包；
`windows-latest` + xmake + LLVM 构建 `client` 与 `server`；产物在 Actions 运行页的 **Artifacts**。

本地构建需要 VS2022、Windows SDK、xmake 与 LLVM（clang-cl）：

```powershell
git clone --depth 1 https://github.com/StavWasPlayZ/Genshin-Instruments.git upstream
python tools\build_packs.py upstream
xmake f -c -y --target_type=client
xmake -y
```

产物在 `bin\genshin-instruments\`：`genshin-instruments.dll`、`manifest.json`、
`packs\RP\genshin_instruments\`、`packs\BP\genshin_instruments\`。

### 安装

1. 解压产物到 `mods\genshin-instruments\`（服务端为 `plugins\genshin-instruments\`）
2. 资源包会被复制进配置目录并自动启用；行为包需要在世界的「行为包」里启用，物品才会出现
   （不改世界设置也可以，用 `V` 键开界面）
3. `lip install github.com/MOJANG-dream/Genshin-Instruments-bedrock` 也可以

### 配置

`config/config.json`，首次启动自动生成：

| 键 | 默认 | 说明 |
| --- | --- | --- |
| `openKey` | `86` (`V`) | 打开乐器界面的按键码 |
| `cycleKey` | `66` (`B`) | 循环切换乐器的按键码 |
| `defaultInstrument` | `windsong_lyre` | `V` 打开的乐器 |
| `playLocally` | `true` | 本机播放（零延迟） |
| `relayToNearby` | `true` | 同步给附近玩家 |
| `relayToSelf` | `false` | 同步时是否也发给自己（避免双声） |
| `relayRadius` | `32` | 同步半径（格） |
| `useStereo` | `false` | 有立体声采样时用立体声 |
| `showKeyLabels` | `true` | 琴键上显示键位 |
| `showBackground` | `true` | 绘制背景板 |
| `transposeOctaves` | `0` | 全局移调（-2..2） |
| `enableDebugLog` | `false` | 调试日志 |

### 网络协议

| 包 | 方向 | 作用 |
| --- | --- | --- |
| `HelloPacket` | C→S | 客户端声明支持自定义包 |
| `OpenInstrumentPacket` | S→C | 打开界面（含乐器 id 与移调） |
| `PlayNotePacket` | C→S | 上报一次按键 |
| `CloseInstrumentPacket` | C→S | 关闭界面 |

服务端只对握过手的连接发自定义包，原版客户端不会收到无法解析的 runtime packet。

### 未移植

长按持续音（Nightwind Horn hold）、鼓类专用界面、MIDI 输入、共享界面、
`ACCURATE_NOTES` 音准修正、第三人称手持模型。

---

## English

### Instruments

| id | name | samples |
| --- | --- | --- |
| `windsong_lyre` | Windsong Lyre | 21 |
| `floral_zither` | Floral Zither | 21 |
| `vintage_lyre` | Vintage Lyre | 21 |
| `glorious_drum` | Arataki's Great and Glorious Drum | don / ka |
| `nightwind_horn` | Nightwind Horn | 14 |
| `ukulele` | Ukulele | 21 |
| `djem_djem_drum` | Djem Djem Drum | 8 |

### Controls

- `V` opens the default instrument, `B` cycles instruments (both rebindable in `config.json`)
- Right-clicking an instrument item opens the same screen (the behaviour pack must be enabled in the world)
- Grid keys: column 1 `Z X C V B N M`, column 2 `A S D F G H J`, column 3 `Q W E R T Y U`
- `Shift` / `Alt` transpose octaves live, `Tab` switches instrument, `Esc` closes
- Left-click a key; hold and drag for a glissando

### Build

A push triggers [`.github/workflows/build.yml`](.github/workflows/build.yml): it shallow-clones the
upstream Java repository (the samples and icons are GPL-3.0 assets and stay out of this repo),
generates the resource/behaviour packs with `tools/build_packs.py`, then builds `client` and
`server` on `windows-latest` with xmake and LLVM. Artifacts land in the run's **Artifacts** section.

Building locally needs VS2022, the Windows SDK, xmake and LLVM (clang-cl):

```powershell
git clone --depth 1 https://github.com/StavWasPlayZ/Genshin-Instruments.git upstream
python tools\build_packs.py upstream
xmake f -c -y --target_type=client
xmake -y
```

The output sits in `bin\genshin-instruments\`: `genshin-instruments.dll`, `manifest.json`,
`packs\RP\genshin_instruments\` and `packs\BP\genshin_instruments\`.

### Install

1. Unzip the build into `mods\genshin-instruments\` (`plugins\genshin-instruments\` for a server)
2. The resource pack is copied into the game's config directory and enabled automatically; the
   behaviour pack has to be enabled in the world's behaviour-pack list for the items to show up
   (or skip that entirely and open the screen with `V`)
3. `lip install github.com/MOJANG-dream/Genshin-Instruments-bedrock` works too

### Configuration

`config/config.json`, written on first launch:

| key | default | meaning |
| --- | --- | --- |
| `openKey` | `86` (`V`) | key code that opens the instrument screen |
| `cycleKey` | `66` (`B`) | key code that cycles instruments |
| `defaultInstrument` | `windsong_lyre` | what `V` opens |
| `playLocally` | `true` | play notes on the client (zero latency) |
| `relayToNearby` | `true` | relay notes to nearby players |
| `relayToSelf` | `false` | also relay back to the player (double sound) |
| `relayRadius` | `32` | relay radius in blocks |
| `useStereo` | `false` | prefer the stereo takes when present |
| `showKeyLabels` | `true` | draw the key letters on the grid |
| `showBackground` | `true` | draw the panel background |
| `transposeOctaves` | `0` | global transposition (-2..2) |
| `enableDebugLog` | `false` | verbose `[gi]` logging |

### Protocol

| packet | direction | purpose |
| --- | --- | --- |
| `HelloPacket` | C→S | the client announces custom-packet support |
| `OpenInstrumentPacket` | S→C | open the screen (instrument id + transposition) |
| `PlayNotePacket` | C→S | report one key press |
| `CloseInstrumentPacket` | C→S | close the screen |

Custom packets are only sent to connections that completed the handshake, so vanilla clients never
receive a runtime packet they cannot parse.

### Not ported

Held notes (Nightwind Horn hold), drum-specific screens, MIDI input, the shared instrument screen,
`ACCURATE_NOTES` intonation, and the third-person held-item model.

---

## 发布 / Releases

给仓库发一个 Release（tag 形如 `v0.1.0`，与 `lip.toml` 的 `version` 对齐）会触发
[`.github/workflows/release.yml`](.github/workflows/release.yml)，构建并上传
`Genshin-Instruments-bedrock-{client,server}-windows-x64.zip`。

Publishing a release (tag like `v0.1.0`, matching `lip.toml`) triggers
[`.github/workflows/release.yml`](.github/workflows/release.yml), which builds and uploads
`Genshin-Instruments-bedrock-{client,server}-windows-x64.zip`.

> 资源包 / 行为包的 uuid + version 一旦改动内容就要同步 bump（`src/pack/ResourcePacks.cpp` 与两个
> `manifest.json`），否则客户端会用缓存里的旧包。
>
> Bump the pack uuid + version whenever the pack content changes (`src/pack/ResourcePacks.cpp` and
> both `manifest.json` files), otherwise the client keeps the cached copy.

## 许可 / License

GPL-3.0，与上游保持一致；音频与图标素材来自上游，构建时下载，不随仓库分发。
GPL-3.0, same as upstream; the audio and icon assets come from the upstream repo at build time and
are not redistributed here.
