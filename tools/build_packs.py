r"""Generates the resource and behaviour packs for the Genshin Instruments port.

Usage:  python tools/build_packs.py [java-assets-dir]
Default source: E:\Github\Genshin-Instruments-src\src\main\resources\assets\genshinstrument
Target: data/packs/RP and data/packs/BP

Bedrock scans a *parent* directory for pack folders, so the packs themselves
live one level down: data/packs/RP/genshin_instruments/manifest.json. The
runtime registers data/packs/RP and data/packs/BP as custom pack sources.
"""

from __future__ import annotations

import json
import struct
import zlib
import shutil
import sys
from pathlib import Path

DEFAULT_SRC = Path(r"E:\Github\Genshin-Instruments-src\src\main\resources\assets\genshinstrument")
# The argument may be that assets directory itself or a checkout root of the
# Java mod (CI clones the upstream repository).
SUFFIX = Path("src/main/resources/assets/genshinstrument")

if len(sys.argv) > 1:
    arg = Path(sys.argv[1]).resolve()
    SRC = arg if (arg / "sounds").is_dir() else arg / SUFFIX
else:
    SRC = DEFAULT_SRC

DST = Path(__file__).resolve().parent.parent / "data" / "packs"

if not (SRC / "sounds").is_dir():
    raise SystemExit(f"sound assets not found under: {SRC}")

RP = DST / "RP" / "genshin_instruments"
BP = DST / "BP" / "genshin_instruments"

RP_UUID = "7d3f1a2b-9c4e-4b7a-8f1d-2e6c5a9b0d41"
RP_MODULE_UUID = "b6c1d2e3-4f5a-4b7c-8d9e-0f1a2b3c4d5e"
BP_UUID = "2b6c8e4f-1a3d-4f5b-9c7e-6d2a0b8f4c53"
BP_MODULE_UUID = "c7d2e3f4-5a6b-4c8d-9e0f-1a2b3c4d5e6f"
PACK_VERSION = [0, 3, 0]

# Java sound directory -> (sound group used in definition keys, sample count)
SOUND_GROUPS = {
    "windsong_lyre": ("windsong_lyre", 21),
    "floral_zither_new": ("floral_zither_new", 21),
    "floral_zither_old": ("floral_zither_old", 21),
    "vintage_lyre": ("vintage_lyre", 21),
    "ukulele": ("ukulele", 21),
    "djem_djem_drum": ("djem_djem_drum", 8),
    "glorious_drum": ("glorious_drum", 2),
    "nightwind_horn/attack": ("nightwind_horn_attack", 14),
    "nightwind_horn/hold": ("nightwind_horn_hold", 14),
}

# instrument id (item), display name, Chinese display name, icon file in the Java assets
ITEMS = [
    ("windsong_lyre", "Windsong Lyre", "风物之诗琴", "windsong_lyre.png"),
    ("floral_zither", "Floral Zither", "镜花之琴", "floral_zither.png"),
    ("vintage_lyre", "Vintage Lyre", "老旧的诗琴", "vintage_lyre.png"),
    ("glorious_drum", "Arataki's Great and Glorious Drum", "荒泷·盛世豪鼓", "glorious_drum.png"),
    ("nightwind_horn", "Nightwind Horn", "晚风圆号", "nightwind_horn.png"),
    ("ukulele", "Ukulele", "悠可琴", "ukulele.png"),
    ("djem_djem_drum", "Djem Djem Drum", "金贝鼓", "djem_djem_drum.png"),
]


def write_json(path: Path, data) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as fh:
        json.dump(data, fh, indent=2, ensure_ascii=False)
        fh.write("\n")


def copy_sounds() -> dict:
    """Copies every sample and returns the sound definitions."""
    definitions = {}
    for java_dir, (group, _count) in SOUND_GROUPS.items():
        source = SRC / "sounds" / java_dir
        if not source.is_dir():
            raise SystemExit(f"missing sound folder: {source}")
        target = RP / "sounds" / "genshin" / group
        target.mkdir(parents=True, exist_ok=True)

        for ogg in sorted(source.glob("*.ogg")):
            stem = ogg.stem
            name = stem.replace(".stereo", "_stereo")
            out = target / f"{name}.ogg"
            shutil.copyfile(ogg, out)
            definitions[f"genshin.{group}.{name}"] = {
                "category": "player",
                "sounds": [
                    {
                        "name": f"genshin/{group}/{name}",
                        "volume": 1.0,
                        "pitch": 1.0,
                        "stream": False,
                        "load_on_low_memory": True,
                    }
                ],
            }
    return definitions


def write_sound_definitions(definitions: dict) -> None:
    write_json(
        RP / "sounds" / "sound_definitions.json",
        {"format_version": "1.14.0", "sound_definitions": definitions},
    )


def copy_item_icons() -> dict:
    textures = {}
    target = RP / "textures" / "items"
    target.mkdir(parents=True, exist_ok=True)

    for item_id, _en, _zh, icon in ITEMS:
        source = SRC / "textures" / "item" / icon
        if not source.is_file():
            raise SystemExit(f"missing icon: {source}")
        shutil.copyfile(source, target / f"{item_id}.png")
        textures[f"genshin_{item_id}"] = {"textures": f"textures/items/{item_id}"}

    write_json(
        RP / "textures" / "item_texture.json",
        {
            "resource_pack_name": "genshin_instruments",
            "texture_name": "atlas.items",
            "texture_data": textures,
        },
    )
    return textures


def write_textures() -> None:
    """The two textures the screen paints itself with.

    ``fillRectangle`` drops its alpha argument on the 26.60 client and a tinted
    quad loses it too, so the panel colour and its transparency travel inside a
    png instead. ``gi_white.png`` stays for tinted glyph work.
    """
    target = RP / "textures" / "ui"
    target.mkdir(parents=True, exist_ok=True)

    def chunk(tag: bytes, payload: bytes) -> bytes:
        body = tag + payload
        return struct.pack(">I", len(payload)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    def png(path: pathlib.Path, rgba: tuple[int, int, int, int]) -> None:
        header = struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)  # 1x1, RGBA
        raw = bytes((0, *rgba))  # filter 0, then the pixel
        data = b"\x89PNG\r\n\x1a\n"
        data += chunk(b"IHDR", header)
        data += chunk(b"IDAT", zlib.compress(raw, 9))
        data += chunk(b"IEND", b"")
        path.write_bytes(data)
        print("texture", path.name, rgba)

    png(target / "gi_white.png", (255, 255, 255, 255))
    png(target / "gi_panel.png", (26, 28, 33, 158))  # dark panel, ~62% opaque


def write_manifests() -> None:
    write_json(
        RP / "manifest.json",
        {
            "format_version": 2,
            "header": {
                "name": "Genshin Instruments Resources",
                "description": "Instrument samples and item icons for the Genshin Instruments mod. 乐器采样与物品图标。",
                "uuid": RP_UUID,
                "version": PACK_VERSION,
                "min_engine_version": [1, 21, 0],
            },
            "modules": [
                {
                    "type": "resources",
                    "uuid": RP_MODULE_UUID,
                    "version": PACK_VERSION,
                }
            ],
        },
    )
    write_json(
        BP / "manifest.json",
        {
            "format_version": 2,
            "header": {
                "name": "Genshin Instruments Behaviour",
                "description": "Instrument items for the Genshin Instruments mod. 乐器物品。",
                "uuid": BP_UUID,
                "version": PACK_VERSION,
                "min_engine_version": [1, 21, 0],
            },
            "modules": [
                {
                    "type": "data",
                    "uuid": BP_MODULE_UUID,
                    "version": PACK_VERSION,
                }
            ],
        },
    )


def write_lang() -> None:
    """Item names and pack titles in both English and Chinese.

    Bedrock looks item names up as ``item.<identifier>`` (and some paths ask for
    ``item.<identifier>.name``), so both spellings are written; the value in the
    behaviour pack stays as the English fallback for engines that ignore lang.
    """
    for locale, index, pack_name, pack_desc in (
        ("en_US", 1, "Genshin Instruments", "Instrument samples and item icons for the Genshin Instruments mod."),
        ("zh_CN", 2, "原神乐器", "为《原神乐器》模组提供乐器采样与物品图标。"),
    ):
        lines = [f"pack.name={pack_name}", f"pack.description={pack_desc}", ""]
        for item_id, en, zh, _icon in ITEMS:
            name = en if index == 1 else zh
            lines.append(f"item.genshin.{item_id}.name={name}")
            lines.append(f"item.genshin.{item_id}={name}")
            lines.append(f"item.genshin:{item_id}={name}")
            lines.append(f"item.genshin:{item_id}.name={name}")
        lines.append("")
        path = RP / "texts" / f"{locale}.lang"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("\n".join(lines), encoding="utf-8", newline="\n")


def copy_gui_textures() -> None:
    """Bring the Java mod's GUI art over so the screen can draw the real keys."""
    source = SRC / "textures" / "gui" / "genshinstrument"
    if not source.is_dir():
        print("  gui textures: none in the java assets")
        return
    target = RP / "textures" / "gui" / "genshinstrument"
    shutil.copytree(source, target, dirs_exist_ok=True)
    print(f"  gui textures: {len(list(target.rglob('*.png')))} png")


def write_items() -> None:
    for item_id, name, _zh, _icon in ITEMS:
        write_json(
            BP / "items" / f"{item_id}.json",
            {
                # 1.21.80+: icon paths live under "textures"/"default" and the
                # display name is looked up through the resource pack lang files,
                # which is how TACZ-Bedrock's items are written.
                "format_version": "1.21.80",
                "minecraft:item": {
                    "description": {
                        "identifier": f"genshin:{item_id}",
                        "menu_category": {"category": "equipment"},
                    },
                    "components": {
                        "minecraft:icon": {"textures": {"default": f"genshin_{item_id}"}},
                        "minecraft:display_name": {"value": f"item.genshin:{item_id}.name"},
                        "minecraft:max_stack_size": 1,
                        "minecraft:hand_equipped": True,
                        "minecraft:use_modifiers": {"use_duration": 3600.0, "movement_modifier": 1.0},
                        "minecraft:should_despawn": False,
                        "minecraft:foil": False,
                        "minecraft:can_destroy_in_creative": False,
                    },
                },
            },
        )


# instrument id -> (key letters, shaped pattern); mirrors the Java mod's
# data/genshinstrument/recipes so the recipes feel identical.
RECIPES = {
    "windsong_lyre": ({"#": "minecraft:oak_planks", "X": "minecraft:string"}, ["#X#", "X# ", "#  "]),
    "vintage_lyre": ({"#": "minecraft:dark_oak_planks", "X": "minecraft:string"}, ["#X#", "X# ", "#  "]),
    "floral_zither": ({"#": "minecraft:jungle_planks", "X": "minecraft:string"}, ["  #", "#X ", "## "]),
    "ukulele": ({"#": "minecraft:birch_planks", "X": "minecraft:string"}, ["  #", "#X ", "## "]),
    "djem_djem_drum": ({"#": "minecraft:birch_planks", "X": "minecraft:leather"}, [" #X", " ##", "#  "]),
    "glorious_drum": ({"#": "minecraft:spruce_planks", "X": "minecraft:leather"}, [" #X", " ##", "#  "]),
    "nightwind_horn": (
        {"#": "minecraft:light_blue_dye", "X": "minecraft:gold_ingot"},
        [" X ", "X#X", "XX "],
    ),
}


def write_recipes() -> None:
    for item_id, (keys, pattern) in RECIPES.items():
        write_json(
            BP / "recipes" / f"{item_id}.json",
            {
                # 1.20.50 is the oldest format the client accepts for shaped
                # recipes and is read by every newer engine too.
                "format_version": "1.20.50",
                "minecraft:recipe_shaped": {
                    # The recipe id must not collide with the item id it makes.
                    "description": {"identifier": f"genshin:{item_id}_recipe"},
                    "tags": ["crafting_table"],
                    "key": {k: {"item": v} for k, v in keys.items()},
                    "pattern": pattern,
                    "result": {"item": f"genshin:{item_id}"},
                    # Without an unlock rule the recipe never shows up in the
                    # recipe book, even though the pack is loaded.
                    "unlock": [{"item": list(keys.values())[0]}],
                },
            },
        )


def main() -> None:
    if not SRC.is_dir():
        raise SystemExit(f"java assets not found: {SRC}")

    definitions = copy_sounds()
    write_sound_definitions(definitions)
    copy_item_icons()
    write_manifests()
    write_textures()
    write_items()
    write_recipes()
    write_lang()
    copy_gui_textures()

    ogg_count = len(list(RP.rglob("*.ogg")))
    print(f"packs written to {DST}")
    print(f"  sound definitions: {len(definitions)}")
    print(f"  ogg files:         {ogg_count}")
    print(f"  items:             {len(ITEMS)}")


if __name__ == "__main__":
    main()
