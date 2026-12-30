"""Converts the item sprites in packaging/sprites/ to the game's sheet format. The build runs this.

Usage:
    python3 -I scripts/gen_sprites.py <sprites dir> <drop-in dir>

Each <game>/<name>.png becomes data/ap/<game>/<name>.anb.yc, a text ycCutter2AnimDef that the game's mod loader converts at startup. The artists named
in each <game>/credits.txt are listed in third_party_notices/sprites/README.md.
"""

import base64
import struct
import sys
import zlib
from pathlib import Path

SIZE = 16

PALETTE = "palettes/global.pal.yc"
# The colors of palettes/global.pal.yc by index. Index 0 is transparent. 70 repeats 61, and index() returns the first.
GLOBAL = (
    "ffffff 000000 0d2030 00177d 211640 871646 4f1507 231712 376d03 172808 151515 415d66 024aca 5a1991 cf3c71 5c3c0d ad4e1a "
    "6ab417 004e00 343434 71a6a1 1880f8 9878a0 ff82ce ae6c37 f87808 8cd612 139d08 7b7b7b bdffca 5ba8ff a675fe 823c3d c59782 "
    "ffe737 beeb71 58d332 a8a8a8 25e2cd 98dcff e2c9ff da655e f5b784 f8b030 f8f888 10a840 d7d7d7 0a98ac 9ba0ef fec9ed e18289 "
    "e2d7b5 cc8f15 b6c121 00604b ffffff 6264dc d59cfc f80828 ffe9c5 939717 157d62 3d34a5 cc69e4 80289e d12d2a 615d0b 635a4e "
    "997f62 bdb5a5 157d62 6d948e 033b79 417061 28303d 6c8276 173e50 1d5057 27616a 347a8b 8c443e 9c7737 c3cb97 402908 6a371e"
).split()

# Every sequence Pickup::Init, InitState and UpdateState play on the pickup's own anim, plus the spawn that vanilla pickup sheets carry. A name the
# sheet lacks is ignored and leaves the previous frame, so all of them exist and show the one frame.
SEQUENCES = ("idle", "spawn", "shine", "buried", "shineBuried")
DELAY = "0.0666666999"

M = 0xFFFFFFFF


def name_hash(name: str) -> int:
    """lookup3 hashlittle with the game's seed 0x539, for inputs of 1 to 12 bytes."""
    k = name.encode()
    assert 0 < len(k) <= 12, name
    a, b, c = ((int.from_bytes(k.ljust(12, b"\0")[i : i + 4], "little") + 0xDEADBEEF + len(k) + 0x539) & M for i in (0, 4, 8))
    for n in (14, 11, 25, 16, 4, 14, 24):
        c = ((c ^ b) - (((b << n) | (b >> (32 - n))) & M)) & M
        a, b, c = b, c, a
    return b


def read_png(path: Path) -> list[tuple[int, int, int, int]]:
    """Pixels of a SIZE x SIZE, 8-bit RGBA, non-interlaced PNG."""
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit(f"{path}: not a PNG")
    pos, idat, head = 8, b"", None
    while pos < len(data):
        size, kind = struct.unpack_from(">I4s", data, pos)
        body = data[pos + 8 : pos + 8 + size]
        pos += 12 + size
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
    w, h, depth, color, _, _, interlace = head
    if (depth, color, interlace) != (8, 6, 0):
        sys.exit(f"{path}: need 8-bit RGBA without interlacing, got depth {depth} color type {color} interlace {interlace}")
    if (w, h) != (SIZE, SIZE):
        sys.exit(f"{path}: need {SIZE}x{SIZE}, got {w}x{h}")
    raw = zlib.decompress(idat)
    stride = w * 4
    prev = bytearray(stride)
    pixels = []
    for y in range(h):
        kind = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1 : (y + 1) * (stride + 1)])
        for i in range(stride):
            left = row[i - 4] if i >= 4 else 0
            up = prev[i]
            corner = prev[i - 4] if i >= 4 else 0
            if kind == 1:
                row[i] = (row[i] + left) & 255
            elif kind == 2:
                row[i] = (row[i] + up) & 255
            elif kind == 3:
                row[i] = (row[i] + (left + up) // 2) & 255
            elif kind == 4:
                p = left + up - corner
                pa, pb, pc = abs(p - left), abs(p - up), abs(p - corner)
                row[i] = (row[i] + (left if pa <= pb and pa <= pc else up if pb <= pc else corner)) & 255
            else:
                assert kind == 0, f"{path}: PNG filter {kind}"
        pixels += [tuple(row[i : i + 4]) for i in range(0, stride, 4)]
        prev = row
    return pixels


def to_indices(path: Path, pixels: list[tuple[int, int, int, int]]) -> bytes:
    out = bytearray()
    for n, (r, g, b, a) in enumerate(pixels):
        color = f"{r:02x}{g:02x}{b:02x}"
        if a == 0:
            out.append(0)
        elif a == 255 and color in GLOBAL[1:]:
            out.append(GLOBAL.index(color, 1))
        else:
            sys.exit(f"{path}: pixel ({n % SIZE}, {n // SIZE}) is #{color} alpha {a}, which is not in {PALETTE}")
    return bytes(out)


def wflz(raw: bytes) -> bytes:
    """A wfLZ stream of literal runs only. The game's wfLZ_Decompress takes a block with length 0 as "copy numLiterals bytes", whatever its distance."""
    runs = [raw[i : i + 255] for i in range(0, len(raw), 255)]
    body = runs[0] + b"".join(struct.pack("<HBB", 0, 0, len(r)) + r for r in runs[1:]) + bytes(4)
    return b"WFLZ" + struct.pack("<IIHBB", len(body), len(raw), 0, 0, len(runs[0])) + body


def unwflz(blob: bytes) -> bytes:
    size = struct.unpack_from("<I", blob, 8)[0]
    out, pos, literals = bytearray(), 16, blob[15]
    while True:
        out += blob[pos : pos + literals]
        pos += literals
        dist, length, literals = struct.unpack_from("<HBB", blob, pos)
        pos += 4
        assert length == 0, "the encoder writes no matches"
        if literals == 0 and dist == 0:
            assert len(out) == size
            return bytes(out)


def sheet(indices: bytes) -> str:
    w = h = SIZE
    blob = wflz(indices)
    assert unwflz(blob) == indices
    # The rects are objects/trinketPickup.anb.yc's: defense_collision here, pickup_collision and world_collision on the sheet. The sprite stands on
    # the origin as that parcel does.
    defense = f"""ycCutter2PropRect
				{{
					m_nameHash: 1585793827,
					centerY: 7.5,
					extentW: 6,
					extentH: 7.5,
					angle: -0,
				}}"""
    sequences = ", ".join(
        f"""ycCutter2Sequence
		{{
			m_nameHash: {name_hash(name)},
			m_name: "{name}",
			m_frames: [ ( Reserve: 1 )
				ycCutter2SequenceFrame
				{{
					m_delay: {DELAY},
				}} ],
			m_props: [ ( Reserve: 1 )
				{defense} ],
		}}"""
        for name in SEQUENCES
    )
    return f"""[YCD Version: 1]
ycCutter2AnimDef
{{
	m_paletteName: "{PALETTE}",
	m_usePointSampler: true,
	m_props: [ ( Reserve: 2 )
		ycCutter2PropRect
		{{
			m_nameHash: 1157633171,
			centerX: 0.5,
			centerY: 8.5,
			extentW: 7.5,
			extentH: 8.5,
			angle: -0,
		}},
		ycCutter2PropRect
		{{
			m_nameHash: 1309445768,
			centerX: 0.5,
			centerY: 7,
			extentW: 7.5,
			extentH: 7,
			angle: -0,
		}} ],
	m_sequences: [ ( Reserve: {len(SEQUENCES)} )
		{sequences} ],
	m_frames: [ ( Reserve: 1 )
		ycCutter2Frame
		{{
			m_textureShadowIdx: -1,
			m_centerY: {-h / 2:g},
			m_width: {w},
			m_height: {h},
			m_quads: [ ( Reserve: 1 )
				ycCutter2FrameQuad
				{{
					m_width: {w},
					m_height: {h},
					m_posX: {-w // 2},
					m_posY: {-h},
				}} ],
		}} ],
	m_textures: [ ( Reserve: 1 )
		ycCutter2Texture
		{{
			m_width: {w},
			m_height: {h},
			m_texData: ycDataBlob
			{{
				size: {len(blob)},
				align: 0,
				data: "{base64.b64encode(blob).decode()}",
			}},
		}} ],
}};
"""


# The trap stand-in is the vanilla bonestone pickup under this palette: the global palette with the bonestone's shadow color (index 52, cc8f15) swapped
# for the black at index 1. The global index goes with it, so the game's screen-wide palettes recolor it like any other black.
TRAP_PALETTE = "bonestoneTrap.pal.yc"
TRAP_SWAPS = {52: 1}


def palette(swaps: dict[int, int]) -> str:
    """A text ycPaletteFormat in the shape the game's own dump has: zero fields left out, unused entries opaque green."""
    used = len(GLOBAL)
    colors = []
    for i in range(255):
        if i == 0:
            fields = {"r": 255, "g": 255, "b": 255}  # transparent: alpha stays 0
        elif i < used:
            rgb = GLOBAL[swaps.get(i, i)]
            fields = {"r": int(rgb[0:2], 16), "g": int(rgb[2:4], 16), "b": int(rgb[4:6], 16), "a": 255}
        else:
            fields = {"g": 255, "a": 255}
        body = "".join(f"\t\t\t{k}: {v},\n" for k, v in fields.items() if v)
        colors.append(f"ycColor\n\t\t{{\n{body}\t\t}}")
    indices = ", ".join(str(swaps.get(i, i)) if 0 < i < used else "" for i in range(255))
    return (
        "[YCD Version: 1]\nycPaletteFormat\n{\n\tm_width: 255,\n"
        f"\tm_paletteWidth: {used},\n"
        "\tm_colors: [ ( Reserve: 255 ) \n\t\t" + ", ".join(colors) + " ],\n"
        f"\tm_globalIndexData: [ ( Reserve: 255 ) {indices},  ],\n}};\n"
    )


def read_credits(folder: Path, names: list[str]) -> dict[str, str]:
    """The artist of each sprite in a game's folder, from its "<name>: <artist>" lines. Every sprite needs one."""
    path = folder / "credits.txt"
    credits = {}
    for line in path.read_text(encoding="utf-8").splitlines() if path.exists() else []:
        if line.strip():
            name, _, artist = (part.strip() for part in line.partition(":"))
            if not artist or name in credits:
                sys.exit(f'{path}: need one "<name>: <artist>" line per sprite, got "{line}"')
            credits[name] = artist
    if missing := sorted(set(names) - set(credits)):
        sys.exit(f"{path}: no credit for {', '.join(missing)}")
    if unknown := sorted(set(credits) - set(names)):
        sys.exit(f"{path}: no PNG for {', '.join(unknown)}")
    return credits


def main() -> None:
    # Hashes read from vanilla sheets.
    assert name_hash("idle") == 1511665218 and name_hash("shine") == 799314479 and name_hash("shadow_size") == 2747715205
    sprites, dropin = Path(sys.argv[1]), Path(sys.argv[2])
    outputs = {f"data/ap/{TRAP_PALETTE}": palette(TRAP_SWAPS)}
    notice = "# Item sprites\n\nEach sprite is used with its artist's permission. The headings are the folders in data/ap/.\n"
    games: dict[str, list[Path]] = {}
    for png in sorted(sprites.rglob("*.png")):
        if png.parent.parent != sprites:
            sys.exit(f"{png}: sprites go in {sprites}/<game>/")
        games.setdefault(png.parent.name, []).append(png)
    for game, pngs in games.items():
        credits = read_credits(sprites / game, [png.stem for png in pngs])
        for png in pngs:
            outputs[f"data/ap/{game}/{png.stem}.anb.yc"] = sheet(to_indices(png, read_png(png)))
        notice += f"\n## {game}\n\n" + "".join(f"- `{name}`: {credits[name]}\n" for name in sorted(credits))
    outputs["third_party_notices/sprites/README.md"] = notice
    for name, text in outputs.items():
        out = dropin / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
