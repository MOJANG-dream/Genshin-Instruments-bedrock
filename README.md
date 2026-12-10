# Genshin Instruments · Bedrock

[中文](README.zh.md) | English

A Bedrock Edition port of [Genshin Instruments](https://github.com/StavWasPlayZ/Genshin-Instruments),
running as a native mod on [LeviLamina](https://levimc.org/LeviLamina/).

Seven instruments, a 3 × 7 grid of 21 keys laid out like the Java edition, semitone transposition,
mouse glissando and shared multiplayer play. Sound goes through the vanilla `PlaySoundPacket` and
`sound_definitions.json`, so no third-party client is needed, and LeviLamina loads the bundled
behavior and resource packs straight from the mod folder, so nothing has to be enabled in game.

## Instruments

| id | name | samples |
| --- | --- | --- |
| `windsong_lyre` | Windsong Lyre | 21 |
| `floral_zither` | Floral Zither | 21 |
| `vintage_lyre` | Vintage Lyre | 21 |
| `glorious_drum` | Arataki's Great and Glorious Drum | don / ka |
| `nightwind_horn` | Nightwind Horn | 14 |
| `ukulele` | Ukulele | 21 |
| `djem_djem_drum` | Djem Djem Drum | 8 |

Item, pack and on-screen text follow the game language: Chinese for a Chinese game, English for
every other language, through the pack's `texts/en_US.lang` and `texts/zh_CN.lang`.

## Controls

- `V` opens the default instrument, `B` cycles instruments (both rebindable in `config.json`)
- Right-clicking an instrument item opens the same screen. The mod lists the resource and behaviour
  packs in every existing world on start-up, so no manual pack selection is needed
- Grid keys: column 1 `Z X C V B N M`, column 2 `A S D F G H J`, column 3 `Q W E R T Y U`
- `Shift` / `Alt` transpose octaves live, `Tab` switches instrument, `Esc` closes
- Left-click a key; hold and drag for a glissando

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

## Install

1. Unzip the build into `mods\genshin-instruments\` (`plugins\genshin-instruments\` for a server)
2. The resource pack is copied into the game's config directory and enabled automatically; the
   behaviour pack has to be enabled in the world's behaviour-pack list for the items to show up
   (or skip that entirely and open the screen with `V`)
3. `lip install github.com/MOJANG-dream/Genshin-Instruments-bedrock` works too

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

Custom packets are only sent to connections that completed the handshake, so vanilla clients never
receive a runtime packet they cannot parse.

## Not ported

Held notes (Nightwind Horn hold), drum-specific screens, MIDI input, the shared instrument screen,
`ACCURATE_NOTES` intonation, and the third-person held-item model.

## Releases

Publishing a release (tag like `v0.1.0`, matching `lip.toml`) triggers
[`.github/workflows/release.yml`](.github/workflows/release.yml), which builds and uploads
`Genshin-Instruments-bedrock-client-windows-x64.zip` and
`Genshin-Instruments-bedrock-server-windows-x64.zip`.

> Bump the pack uuid + version whenever the pack content changes (`src/pack/ResourcePacks.cpp` and
> both `manifest.json` files), otherwise the client keeps the cached copy.

## License

GPL-3.0, same as upstream. The audio and icon assets come from the upstream repository at build
time and are not redistributed here.
