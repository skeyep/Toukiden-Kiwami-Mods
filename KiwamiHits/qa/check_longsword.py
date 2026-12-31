"""Compare local KiwamiLS animation labels against its current attack list, read only."""
import argparse
import csv
from pathlib import Path
import re
from struct import unpack_from

HERE = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sword", type=Path, default=HERE.parent / "KiwamiLS")
    parser.add_argument("--cache", type=Path)
    args = parser.parse_args()
    cache = args.cache or args.sword / "motion/cache/inplace"
    source = (HERE / "src/longsword.hpp").read_text(encoding="utf-8")
    offset = int(re.search(r"branchOffset\s*=\s*(\d+)", source).group(1))
    titles = {int(i): n for i, n in re.findall(r'\{(\d+),L"([^"]+)"\}', source)}
    with (args.sword / "combat/attacks.csv").open(encoding="utf-8-sig", newline="") as table:
        used = {int(r["clip"]) for r in csv.DictReader(table) if int(r["phase"]) >= 0}
    # Compare only public move labels with this local optional mod's UI.
    source_ui = (args.sword / "combat/combat.cpp").read_text(encoding="utf-8-sig")
    definitions = source_ui.split("const wchar_t* moveName(", 1)[1].split("switch(clip)", 1)[1].split("\n}", 1)[0]
    ui = {int(i): name for cases, name in re.findall(r'((?:case\s+\d+:\s*)+)return\s+L"([^"]+)"', definitions)
          for i in re.findall(r'case\s+(\d+)', cases)}
    differences = {i: (title, ui.get(i)) for i, title in titles.items() if ui.get(i) != title}
    if differences:
        raise ValueError(f"Labels differ from current in-game guide {differences}")
    print(f"Matched {len(titles)} motion labels against the in-game guide.")
    clips = {}
    for file in cache.glob("*.g2a"):
        data = file.read_bytes()
        _, _, size, rate, info, length, count = unpack_from("<7I", data)
        start = 28 + 4 * (info >> 20) + length
        if (data[:8] != b"_A2G0300" or rate != 0x42700000 or
                len(data) != size or size != start + 32 * count):
            raise ValueError(f"Unexpected animation layout for {file.name}")
        clips[int(file.stem)] = info, data[start:]
    if not used or used - titles.keys() or titles.keys() - clips.keys():
        raise ValueError(f"Unlabelled damage clips {sorted(used - titles.keys())}, "
                         f"uncached labelled clips {sorted(titles.keys() - clips.keys())}")
    print(f"Clips={len(clips)}, label references={len(titles)}, damage clips={len(used)}.")
    pairs = set()
    for clip, (info, data) in sorted(clips.items()):
        matches = [i for i in titles if clips[i][0] == info and clips[i][1][:768] == data[:768]
                   and (i not in (341, 349) or clips[i][1][offset:offset+32] == data[offset:offset+32])]
        labels = {titles[i] for i in matches}
        if len(matches) > 1:
            if tuple(matches) not in {(213, 292), (344, 393), (350, 351)} or clip not in matches:
                raise ValueError(f"Unexpected shared motion {matches}, clip {clip}")
            if any(clips[i] != clips[clip] for i in matches):
                raise ValueError(f"Prefix collision with non-identical motion data {matches}")
        elif labels != ({titles[clip]} if clip in titles else set()):
            raise ValueError(f"Conflicting label on {clip}, matched {matches}, labels {labels}")
        if len(matches) > 1:
            pairs.add(tuple(matches))
    # The plugin uses one startup table even when a model switches to the stock grip.
    alt = cache.parent / "standard" / "inplace"
    if alt.is_dir():
        if {int(f.stem) for f in alt.glob("*.g2a")} != set(clips):
            raise ValueError("Grip versions use different clip sets")
        for f in sorted(alt.glob("*.g2a")):
            i = int(f.stem)
            raw = f.read_bytes()
            _, _, size, rate, info, length, count = unpack_from("<7I", raw)
            start = 28 + 4 * (info >> 20) + length
            if raw[:8] != b"_A2G0300" or len(raw) != size or rate != 0x42700000 or size != start + 32 * count:
                raise ValueError(f"Invalid alternate motion {i}")
            data = raw[start:]
            matches = [j for j in titles if clips[j][0] == info and clips[j][1][:768] == data[:768]
                       and (j not in (341, 349) or len(data) >= offset + 32 and
                            clips[j][1][offset:offset+32] == data[offset:offset+32])]
            if not ((not matches and i not in titles) or matches == [i] or
                    (tuple(matches) in pairs and i in matches)):
                raise ValueError(f"Wrong label with standard grip on {i}, matched {matches}")
        print(f"Standard-grip cross-check passed for {len(clips)} motions.")
    for ids in sorted(pairs):
        print(f"Shared motion {ids}, MV discriminator for {titles[ids[0]]} / {titles[ids[1]]}.")
    print("All damage clips have labels, no unexpected ambiguities.")


if __name__ == "__main__":
    main()
