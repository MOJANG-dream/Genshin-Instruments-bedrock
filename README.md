# Genshin Instruments · Bedrock

[中文](README.zh.md) | English

![The seven instruments](docs/preview/instruments.png)

A Bedrock Edition port of [Genshin Instruments](https://github.com/StavWasPlayZ/Genshin-Instruments),
running as a native mod on [LeviLamina](https://levimc.org/LeviLamina/).

Seven instruments, a 3 × 7 board of 21 keys laid out like the Java edition, semitone transposition,
mouse glissando, sustained notes while a key is held, and shared multiplayer play. Sound goes through
the vanilla `PlaySoundPacket` and the pack's `sound_definitions.json`, so nothing else has to be
installed. LeviLamina mounts the bundled behaviour and resource packs straight from the mod folder —
the items, their textures and the crafting recipes are live without enabling anything in game.

| | |
| --- | --- |
| ![The board](docs/preview/board.png) | **The board**<br>`V` opens it, `B` cycles instruments, `Tab` switches while it is open. Keys are laid out like the Java screen: column 1 `Z X C V B N M`, column 2 `A S D F G H J`, column 3 `Q W E R T Y U`, with the three clefs on the left. The panel is translucent, so the world and the HUD stay visible while playing.<br><br>The drums use their own layouts: the 2 × 4 Djem Djem Drum and the 2 × 2 Glorious Drum, both placed lower on the screen like the Java version. |

## Instruments

| id | name | 名称 | samples |
| --- | --- | --- | --- |
| `windsong_lyre` | Windsong Lyre | 风物之诗琴 | 21 |
| `floral_zither` | Floral Zither | 镜花之琴 | 21 |
| `vintage_lyre` | Vintage Lyre | 老旧的诗琴 | 21 |
| `glorious_drum` | Arataki's Great and Glorious Drum | 荒泷·盛世豪鼓 | don / ka |
| `nightwind_horn` | Nightwind Horn | 晚风圆号 | 14 |
| `ukulele` | Ukulele | 悠可琴 | 21 |
| `djem_djem_drum` | Djem Djem Drum | 金贝鼓 | 8 |

Every instrument can be crafted at a crafting table, with recipes taken from the Java mod (string and
planks for the lyres, iron and leather for the drum, and so on). Item names, the screen and the recipe
book follow the game language: Chinese for a Chinese game, English for every other language, through
the pack's `texts/en_US.lang` and `texts/zh_CN.lang`.

## Controls

- `V` opens the default instrument, `B` cycles instruments (both rebindable in `config.json`)
- Right-clicking an instrument item opens the same screen
- Grid keys: column 1 `Z X C V B N M`, column 2 `A S D F G H J`, column 3 `Q W E R T Y U`
- `Shift` / `Alt` transpose octaves live, `Tab` switches instrument, `Esc` closes
- Left-click a key, hold and drag for a glissando; holding a string or wind note keeps it sounding

## Install

1. `lip install github.com/MOJANG-dream/Genshin-Instruments-bedrock`, or unzip a release into
   `mods\genshin-instruments\` (`plugins\genshin-instruments\` on a server)
2. Start the game — the resource pack, the behavior pack and the recipes are mounted by LeviLamina
   from the mod folder, no manual pack selection

The client build needs LeviLamina `>26.60.6 <26.61.0`; the server build works on `26.60.*`.

## Build

A push triggers [`.github/workflows/build.yml`](.github/workflows/build.yml): it shallow-clones the
upstream Java repository (the samples and icons are GPL-3.0 assets and stay out of this repo),
generates the resource and behaviour packs with `tools/build_packs.py`, then builds `client` and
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

## Configuration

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

## Protocol

| packet | direction | purpose |
| --- | --- | --- |
| `HelloPacket` | C→S | the client announces custom-packet support |
| `OpenInstrumentPacket` | S→C | open the screen (instrument id + transposition) |
| `PlayNotePacket` | C→S | report one key press |
| `CloseInstrumentPacket` | C→S | close the screen |

## Credits

- [Genshin Instruments](https://github.com/StavWasPlayZ/Genshin-Instruments) by StavWasPlayZ (GPL-3.0):
  the original mod, its samples, icons and recipes
- [LeviLamina](https://levimc.org/LeviLamina/) and [lip](https://levimc.org/lip/): the mod loader and
  package manager this is built against

Licensed under GPL-3.0, like the original.
