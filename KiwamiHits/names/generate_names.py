"""Generate/verify the native attack name lookup for the installed Kiwami PC build.

Reads the supplied executables and a few game archive entries. Only writes the local
lookup header with --write. No process access, external libraries, or archive edits.
"""
from __future__ import annotations

import argparse
from collections import Counter
from pathlib import Path
from struct import pack, unpack_from
import re
import zlib


HERE = Path(__file__).resolve().parent
GAME = HERE.parent.parent
LANGS = ("tw", "en", "ja")
WEAPONS = (
    ("Tachi", "太刀"), ("DoubleSword", "双刀"), ("Spear", "长枪"),
    ("Fist", "手甲"), ("ChainSickle", "锁镰"), ("Bow", "弓"),
    ("Rod", "金碎棒"), ("PoleSword", "薙刀"), ("Rifle", "铳"),
)


def require(ok: bool, why: str) -> None:
    if not ok:
        raise ValueError(why)


def u16(data: bytes, offset: int) -> int:
    return unpack_from("<H", data, offset)[0]


def u32(data: bytes, offset: int) -> int:
    return unpack_from("<I", data, offset)[0]


def rtti(path: Path) -> tuple[int, list[int]]:
    """Locate the primary vtable of each CActUnitPlayer<Weapon> from MSVC metadata."""
    image = path.read_bytes()
    pe = u32(image, 0x3C)
    require(image[pe:pe + 6] == b"PE\0\0\x64\x86", "Expecting a Win64 image")
    base = unpack_from("<Q", image, pe + 24 + 24)[0]
    sections = {}
    for i in range(u16(image, pe + 6)):
        p = pe + 24 + u16(image, pe + 20) + i * 40
        name = image[p:p + 8].rstrip(b"\0")
        rva, size, at = unpack_from("<3I", image, p + 12)
        sections[name] = rva, image[at:at + size]
    rv, ro = sections[b".rdata"]
    dv, data = sections[b".data"]
    result = []
    for suffix, _ in WEAPONS:
        name = (".?AVCActUnitPlayer" + suffix + "@@\0").encode()
        require(data.count(name) == 1, f"Unknown or duplicate RTTI name {suffix}")
        desc = dv + data.index(name) - 16
        key = pack("<4I", 1, 0, 0, desc)
        pos = [m.start() for m in re.finditer(re.escape(key), ro)
               if u32(ro, m.start() + 20) == rv + m.start()]
        require(len(pos) == 1, f"Unexpected complete object locator for {suffix}")
        ptr = pack("<Q", base + rv + pos[0])
        require(ro.count(ptr) == 1, f"Unknown primary vtable for {suffix}")
        result.append(rv + ro.index(ptr) + 8)
    return u32(image, pe + 8), result


def archive_entry(game: Path, arc: int, slot: int) -> bytes:
    index = (game / f"LINKDATA{arc}.IDX").read_bytes()
    offset, size, packed, zipped = unpack_from("<4Q", index, 32 * slot)
    require(0 < size <= 512 * 1024 and 0 < packed <= 512 * 1024, "Unexpected table size")
    with (game / f"LINKDATA{arc}.BIN").open("rb") as f:
        f.seek(offset)
        data = f.read(packed)
    require(len(data) == packed, f"Truncated archive {arc}/{slot}")
    if not zipped:
        require(size == packed, "Bad uncompressed size")
        return data
    stride, count, raw_size = unpack_from("<3I", data)
    require(zipped == 1 and stride == 65536 and count <= 8 and raw_size == size,
            "Unknown table compression")
    at = (12 + 4 * count + 127) & ~127
    out = bytearray()
    for n in unpack_from(f"<{count}I", data, 12):
        require(n > 4 and at + n <= packed, "Invalid chunk offset")
        body = data[at:at + n]
        if u32(body, 0) + 4 == n:
            dec = zlib.decompressobj()
            body = dec.decompress(body[4:], stride + 1)
            require(dec.eof, "Invalid compressed table")
        require(len(body) == min(stride, size - len(out)), "Incorrect chunk length")
        out.extend(body)
        at = (at + n + 127) & ~127
    require(len(out) == size, "Truncated table")
    return bytes(out)


def blocks(data: bytes, idx: int, stride: int, count: int) -> list[bytes]:
    off, length = unpack_from("<2I", data, idx * 8 + 4)
    require(u32(data, 0) == 8 and length == stride * count and off + length <= len(data),
            f"Unexpected layout in subtable {idx}")
    return [data[pos:pos + stride] for pos in range(off, off + length, stride)]


def verify_skills(data: bytes, guide: bytes) -> None:
    """Follow active skill -> condition/change -> projectile in LINKDATA2[1748]."""
    def record(section: int, idx: int, n: int) -> tuple[int, ...]:
        off, size = unpack_from("<2I", data, 4 + 8 * section)
        require(u32(data, 0) == 4 and off + size <= len(data) and idx < u32(data, off),
                "Unexpected skill table header")
        pos = u32(data, off + 4 + idx * 4)
        require(pos + n * 2 <= size, "Truncated skill")
        row = unpack_from(f"<{n}H", data, off + pos)
        require(row[0] == idx, "Unexpected skill ID")
        return row

    def text(base: int, idx: int) -> str:
        pos = base + u32(guide, base + 8 * idx)
        return guide[pos:guide.index(0, pos)].decode("cp950")

    for skill, title, change, shot in (
        (7, "天岩戶", 440, 210), (14, "追驅", 21, 140), (14, "追驅", 608, 145),
        (15, "連昇", 22, 160), (16, "破敵之法", 23, 180),
        (21, "祓殿", 30, 190), (22, "虛空之顎", 34, 202),
    ):
        act = record(0, skill, 32)
        route = record(3, change, 6)
        require(text(0x26004, skill) == title and change in act[8:30:2] and
                route[1:4] == (shot, 65535, skill) and route[5] == 150,
                f"Unexpected route for {title}")
        if skill == 7:
            condition = act[act.index(change) - 1]
            passive = record(2, condition, 4)[1]
            require(passive == 244 and text(0x26904, passive) == "天岩戶強化‧威壓",
                    "Unexpected condition for 天岩戶")


def verify_routes(weapon: str, actions: list[bytes], attacks: list[bytes],
                  bullets: list[bytes]) -> None:
    def projectile(shot: int, logical: int, count: int = 1) -> None:
        for j in range(count):
            require(u16(bullets[shot + j], 0x40) == logical + j,
                    f"{weapon} projectile {shot+j} no longer hits row {logical+j}")

    def tag(key: int, ids: str) -> None:
        # TW RVA 0x84CD8 expands these four bytes into attack/skill flags.
        rows = [i for i, row in enumerate(attacks)
                if key in row[0x2D:0x31] and u16(row, 0xE) > 0]
        require(rows == list(expand(ids)), f"{weapon} tag {key} has unexpected rows {rows}")

    require(actions[26][0x5C] == 100 and u16(attacks[100], 12) == 50, "Purification route")
    projectile(50, 100)
    projectile(140, 210, 5)
    projectile(145, 210, 5)
    require(all(bullets[160 + j][0x36] == 170 + j for j in range(5)), "連昇 children")
    projectile(170, 220, 5)
    projectile(180, 230, 5)
    projectile(190, 240)
    require(bullets[202][0x37] == 203, "虛空之顎 child")
    projectile(203, 248)
    projectile(210, 250)
    require(u32(attacks[254], 0) == 0x40002 and
            u16(attacks[254], 12) == (30 if weapon == "Rod" else 220),
            "Linked attack setup")
    if weapon == "Tachi":
        projectile(0, 60, 40)
        tag(30, "60-99,111-112")
        tag(31, "8-9,38-39")
        tag(34, "24-28,54-58")
        require(actions[173][0x5B:0x5F] == bytes((30, 29, 154, 18)),
                "Charged follow-up profile")
    elif weapon == "DoubleSword":
        tag(41, "56,58,60,62")
        tag(42, "51")
        tag(43, "80-81,83-86")
        tag(44, "70")
    elif weapon == "Spear":
        tag(8, "106")
        tag(16, "110-113")
        tag(56, "81-85,93-96")
        tag(59, "53-56")
        for i, shot in enumerate((70, 75, 82)):
            require(u16(attacks[110 + i], 12) == shot, "Linked spear shot")
            projectile(shot, 113)
    elif weapon == "Fist":
        tag(68, "70-72")
        require([i for i, row in enumerate(attacks) if u32(row, 4) & 0x20000000]
                == [65, 66, 67], "Unexpected explosion trigger")
        projectile(40, 70, 3)
    elif weapon == "ChainSickle":
        tag(47, "0-4,14-17,20,25-28,30-33,41-42,60-63,65-68")
        tag(49, "25-28,30-33,60-63,65-68")
        tag(50, "44-45,47-48")
    elif weapon == "Bow":
        tag(61, "0-3,35-38,40-43,110-113")
        tag(62, "47,51,115,117")
        tag(63, "53,120")
        tag(64, "55,57,122,124")
        tag(65, "45-46")
        tag(66, "10-13")
        tag(67, "70-73,78")
        projectile(70, 70, 4)
        projectile(78, 78)
    elif weapon == "Rod":
        tag(69, "37-44,50-53")
        tag(70, "62-77,79-98,102-109,111-150")
    elif weapon == "PoleSword":
        tag(71, "25-34,36")
        tag(73, "8,10")
        tag(74, "21-23")
    elif weapon == "Rifle":
        tag(8, "50")
        tag(16, "52-54")


def included(row: bytes) -> bool:
    # TW RVA 0x29CC0. Empty entries map to 0xFFFF. Zero power can still be live.
    return bool(row[0x1D] != 0xFF or u32(row, 0) & 0x102 or u32(row, 4) & 0x08000000)


def expand(spec: str):
    for item in spec.split(","):
        a, sep, b = item.partition("-")
        start, end = int(a), int(b if sep else a)
        require(0 <= start <= end < 255, f"Invalid logical id range {item}")
        yield from range(start, end + 1)


def family_map(guide: bytes):
    result = {k: {} for k, _ in WEAPONS}
    keys = [None]
    for no, line in enumerate((HERE / "moves.tsv").read_text("utf8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        weapon, title, ids, note = line.split("\t")
        require(weapon in result or weapon == "*", f"Unrecognized weapon on line {no}")
        require(1 <= len(title) <= 8 and re.fullmatch("[\u3400-\u9fff·❶❷❸❹❺]+", title),
                f"Unexpected display name {title}")
        offset = int(note.split(".")[0], 16)
        require(guide[offset - 1] == 0 and guide[offset] != 0, f"Guide offset in line {no}")
        guide[offset:guide.index(0, offset)].decode("cp950")
        if title not in keys:
            keys.append(title)
        for key in result if weapon == "*" else [weapon]:
            for logical in expand(ids):
                require(logical not in result[key], f"Duplicate mapping {key} {logical}")
                result[key][logical] = keys.index(title)
    require(len(keys) < 256, "Too many family names")
    return keys, result


def ints(values: list[int]) -> list[str]:
    return ["        " + ",".join(map(str, values[i:i+24])) + ","
            for i in range(0, len(values), 24)]


def generate(game: Path) -> str:
    guide = archive_entry(game, 0, 64)
    require(guide[0x36255:0x3625B].decode("cp950") == "翻身斬", "Unexpected TW guide")
    verify_skills(archive_entry(game, 2, 1748), guide)
    names, mapping = family_map(guide)
    pe = [rtti(game / f"ToukidenKiwami_{lang}.exe") for lang in LANGS]
    lines = [
        "// Generated by generate_names.py using the local game and moves.tsv.",
        "// Do not edit. Rows map to names, not damage. Unknown identifiers map to zero.",
        "inline constexpr const wchar_t* titles[] = {",
        "    nullptr,",
    ]
    lines.extend(f'    L"{name}",' for name in names[1:])
    lines.append("};")
    lines.append("inline constexpr unsigned timestamps[3] = {" +
                 ", ".join(hex(stamp) for stamp, _ in pe) + "};")
    lines.append("inline constexpr NativeTable tables[] = {")
    coverage = Counter()
    for idx, (weapon, label) in enumerate(WEAPONS):
        slot = 1431 + idx
        raw = archive_entry(game, 2, slot)
        require(raw == archive_entry(game, 2, slot + 9), f"Variant mismatch {weapon}")
        actions = blocks(raw, 0, 0x74, 500)
        attacks = blocks(raw, 1, 0x34, 256)
        verify_routes(weapon, actions, attacks, blocks(raw, 2, 0x4C, 255))
        phys = [i for i, attack in enumerate(attacks) if included(attack)]
        valid = {i for i in phys if u16(attacks[i], 0xE) > 0}
        entries = mapping[weapon]
        require(not entries.keys() - valid, f"{weapon} invalid rows {entries.keys() - valid}")
        # Action hint only for data with a unique direct family. For detached shots and
        # delayed damage the logical attack ID always wins, even if the action changed.
        action_hints = []
        for action, a in enumerate(actions):
            possibilities = {entries.get(b, 0) for b in a[0x5C:0x61] if b in valid}
            hint = next(iter(possibilities)) if len(possibilities) == 1 else 0
            if weapon == "Tachi" and action == 173:
                hint = entries[29]  # Its blade profile (18) also occurs in action 157.
            if weapon == "Fist" and action == 155:
                hint = entries[2]  # Alternate route to punch two on motion 103.
            action_hints.append(hint)
        action_hints = action_hints[:max(i for i,v in enumerate(action_hints) if v)+1]
        require(len(action_hints) <= 500, "Too many action hints")
        by_logical = [entries.get(n, 0) for n in range(256)]
        vtables = ", ".join(hex(t[idx]) for _, t in pe)
        lines += [
            f'    {{Weapon::{weapon}, L"{label}", {{{vtables}}}, {len(phys)},',
            "     { // physical row -> logical ID",
            *ints(phys), "     },",
            "     { // logical ID -> title index",
            *ints(by_logical), "     },",
            "     { // action ID -> unambiguous direct family, when both row IDs are absent",
            *ints(action_hints), "     }},",
        ]
        direct = {b for a in actions for b in a[0x5C:0x61] if b in valid}
        direct |= {a[0x5B] + b for a in actions if a[0x5B] != 255
                   for b in a[0x5C:0x61] if a[0x5B] + b in valid}
        coverage.update(physical=len(phys), positive=len(valid),
                        named=len(entries), direct=len(direct), direct_named=len(direct & entries.keys()))
        missing = sorted(valid - entries.keys())
        print(f"{slot} {weapon:12} physical {len(phys):3}, named {len(entries):3}/{len(valid):3}, "
              f"direct {len(direct & entries.keys()):3}/{len(direct):3}, "
              f"unmapped {missing}")
    print(f"{len(names)-1} distinct labels. Totals {dict(coverage)}")
    lines += ["};", ""]
    return "\n".join(lines)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--game", type=Path, default=GAME)
    cli.add_argument("--write", action="store_true", help="Update move_data.inc")
    args = cli.parse_args()
    expected = generate(args.game)
    path = HERE / "move_data.inc"
    if args.write:
        path.write_text(expected, encoding="utf8", newline="\n")
    require(path.read_text("utf8") == expected, "Stale lookup. Regenerate with --write.")
    print("Verified move_data.inc")

