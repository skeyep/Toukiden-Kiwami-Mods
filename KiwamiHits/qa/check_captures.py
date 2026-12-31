"""Recheck the saved single-player samples. No game process or SDK required."""
import argparse
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
ROOT = HERE / "evidence"
FULL = False


def capture(name):
    """Only the overlay's own text fixtures ship with the repository."""
    path = ROOT / name if FULL else HERE / "samples" / Path(name).with_suffix(".txt")
    return path.read_text(encoding="utf-8-sig")



PATTERN = re.compile(
    r"(?P<tick>\d+)/(?P<tid>\d+) hit action=(?P<action>-?\d+) row=(?P<row>-?\d+) "
    r"logical=(?P<logical>-?\d+) clip=(?P<clip>-?\d+) move=(?P<name>\S+) "
    r"hp=(?P<hp>\d+)->(?P<end>\d+) part=(?P<part>\d+) partLoss=(?P<loss>\d+) "
    r"amount=(?P<amount>\d+) crit=(?P<crit>[01]) pos=(?P<point>[^ ]+) calc=(?P<calc>[\d.]+)(?: mv=(?P<mv>\d+))?"
)


def require(condition, context):
    if not condition:
        raise ValueError(context)


def read(file, stamp, resolution, size):
    lines = capture(file).splitlines()
    require(f"build={stamp}" in lines[0], file)
    require(any(f"D3D11 {resolution} " in line and "hr=00000000" in line for line in lines), file)
    events = []
    draws = 0
    for line in lines:
        if " draw " in line:
            require(f" draw {resolution} " in line and line.endswith(" ok=1"), line)
            draws += 1
        if " hit " not in line:
            continue
        match = PATTERN.fullmatch(line)
        require(match, line)
        event = {key: (val if key in ("name", "point", "calc") else int(val or 0))
                 for key, val in match.groupdict().items()}
        # In this final TW test the player has set ShowPartOnly=0.
        hp_only = file == "tw1080.log" and event["tick"] == 6724078
        expected = max(0, event["hp"] - event["end"]) or (0 if hp_only else event["loss"])
        require(expected == event["amount"], line)
        if hp_only:
            require(event["loss"] == 25 and event["part"] == 8, line)
        events.append(event)
    shown = [e for e in events if e["amount"]]
    require(len(events) == size and draws > 0, file)
    print(f'{file}  contacts={len(events)}, positive={len(shown)}, '
          f'critical={sum(e["crit"] for e in shown)}, distinct labels={len({e["name"] for e in shown})}, '
          f'draw batches={draws}')
    return events


def labels(events):
    return [(e["name"], e["amount"]) for e in events if e["amount"]]


def revision101():
    en = read("en101.log", "560897f6", "1920x1080", 5)
    jp = read("ja101.log", "56089783", "1280x720", 11)
    tw = read("tw101.log", "5608987e", "1920x1080", 47)
    for lang, refs in [("en", 0), ("ja", 68), ("tw", 68)]:
        data = capture(f"{lang}101.log")
        require("KiwamiHits 1.0.1 " in data and f"motionRefs={refs} " in data, lang)
        require("glyphs=164 hr=00000000" in data and "failed" not in data, lang)
    require(labels(en) == [("拔刀攻击", 39), ("速攻击❷", 31), ("速攻击❸", 31),
            ("速攻击❹", 42), ("强攻击❶", 47)], "EN with no sword mod")
    require(en[3]["end"] == 277 and en[4]["hp"] == 230 and en[4]["end"] == 183, "hide one hit, restore")
    require(labels(jp[:7]) == [("速攻击❶", 31), ("速攻击❷", 31), ("速攻击❸", 31),
            ("速攻击❹", 42), ("强攻击❶", 47), ("强攻击❷", 47), ("强攻击❸", 62)], "seven stages")
    require(labels(jp[8:]) == [("真空斩", 62), ("真空斩·追击", 35)] and jp[-1]["amount"] == 0 and
            jp[-1]["hp"] == jp[-1]["end"] == 1, "charged follow-up, 1 HP floor")
    if FULL:
        ls = (ROOT / "ls101.log").read_text(encoding="utf-8-sig")
        signed = [(e["tick"], e["tid"], e["clip"], e["hp"], e["end"]) for e in tw if e["clip"] >= 0]
        events = [tuple(map(int, row)) for row in re.findall(
            r"(?m)^(\d+) t(\d+) f\d+ STRIKE (\d+)\.\d+ .*? sent1 (\d+) -> (\d+) ", ls)]
        require("start clips=104" in ls and len(signed) == 3 and events == signed, "KiwamiLS event correlation")
    require(labels(tw[6:9]) == [("气刃斩·一", 41), ("突刺", 53), ("踏步斩", 71)], "sword integration")
    if FULL:
        switch = re.search(r"(?m)^(\d+) t\d+ f\d+ sword mode 0", ls)
        require(switch and tw[8]["tick"] < int(switch[1]) < tw[9]["tick"], "mode transition")
    require(labels(tw[9:13]) == [("速攻击❶", 59), ("速攻击❷", 89), ("速攻击❷", 35),
            ("速攻击❶", 52)], "native sword after switch and detach")
    a, b = tw[10:12]
    require(a["tick"] == b["tick"] and a["point"] != b["point"] and a["crit"] and not b["crit"]
            and b["end"] == 0 and b["amount"] == b["hp"] < float(b["calc"]), "mixed crit and overkill")
    boss = tw[13:]
    require(all(e["hp"] == e["end"] == 12000 for e in boss), "boss HP intact")
    require(sum(e["amount"] for e in boss) == 2592 - 2123, "aggregate surface pool, no double count")
    require(sum(e["amount"] for e in boss if e["part"] == 5 and e["tick"] < 8819187) == 756 - 689,
            "limb 5 measured independently")
    releases = [e for e in boss if e["tick"] == 8940562]
    require([(e["part"], e["amount"]) for e in releases] == [(2, 3), (0, 2), (5, 14), (3, 9), (4, 14)]
            and all(e["name"] == "解放残心" for e in releases)
            and sum(e["amount"] for e in releases) == 2165 - 2123, "five mark releases, 42 surface loss")
    require(sum(e["amount"] == 0 for e in boss) == 11, "no extra zeroes for marks")
    if FULL:
        slots = (ROOT / "slots101.log").read_text(encoding="utf-8-sig").split("Stage ")[1:]
        require(len(slots) == 3, "solo, coexistence, detach")
        for i, block in enumerate(slots):
            for offset in ("0000c1f0", "0000c620", "003db2a0"):
                require(offset + " D3DCOMPILER_43.dll" in block, (i, offset))
            for offset in ("0000b450", "0000be60"):
                require(offset + (" LabTemp-" if i == 1 else " original ") in block, (i, offset))
    current = tw + en + jp
    print(f'v1.0.1  {len(current)} contacts, {sum(bool(e["amount"]) for e in current)} positive, '
          f'{sum(e["crit"] for e in current if e["amount"])} critical, HP and surface pool verified.')


def revision102():
    """Verify the distributed DLL in three builds with and without the sword cache."""
    en = read("en102.log", "560897f6", "1920x1080", 11)
    jp = read("ja102.log", "56089783", "1280x720", 6)
    mix = read("mix102.log", "5608987e", "1920x1080", 14)
    tw = read("tw102.log", "5608987e", "1920x1080", 13)
    for lang, refs in [("en", 0), ("ja", 0), ("tw", 0), ("mix", 68)]:
        data = capture(f"{lang}102.log")
        require("KiwamiHits 1.0.2 " in data and f"motionRefs={refs} " in data, lang)
        require("glyphs=184 hr=00000000" in data and "failed" not in data and "no camera" not in data, lang)
    require(labels(en) == [("拔刀攻击", 39), ("速攻击❷", 31), ("速攻击❸", 31), ("速攻击❹", 42),
            ("强攻击❶", 47), ("强攻击❷", 47), ("强攻击❸", 62), ("真空斩", 62),
            ("真空斩·追击", 47), ("速攻击❶", 11)], "EN stages and both special strikes")
    require(en[-1]["name"] == "翻身斩" and en[-1]["hp"] == en[-1]["end"] == 1, "no zero from EN")
    require(labels(jp) == [("拔刀攻击", 39), ("翻身斩", 31), ("真空斩", 93), ("真空斩·追击", 47),
            ("速攻击❶", 31), ("速攻击❶", 31)], "JA camera and staged charge")
    require(jp[3]["end"] == 210 and jp[4]["hp"] == 179, "hidden 31 HP during disabled window")
    jp_data = capture("ja102.log")
    shifts = [float(a) - float(b) for a, b in re.findall(
        r"origin=[\d.]+,([\d.]+) center=[\d.]+,([\d.]+)", jp_data)]
    require(abs(shifts[-2]-shifts[-1]-33) < .15, "reloaded Lift 65 and 32 at 720p")
    if FULL:
        independent = (ROOT / "lsmix102.log").read_text(encoding="utf-8-sig")
        observed = [(e["tick"], e["tid"], e["clip"], e["mv"], e["hp"], e["end"]) for e in mix if e["clip"] >= 0]
        reference = [tuple(map(int, row)) for row in re.findall(
            r"(?m)^(\d+) t(\d+) f\d+ STRIKE (\d+)\.\d+ .*? mv(\d+) sent1 (\d+) -> (\d+) ", independent)]
        require("start clips=112" in independent and len(observed) == 10 and reference == observed,
                "same tick, thread, motion, power parameter, and HP as KiwamiLS")
        toggles = [int(n) for n in re.findall(r"(?m)^(\d+) t\d+ f\d+ sword mode [01]", independent)]
        require(len(toggles) == 2 and mix[7]["tick"] < toggles[0] < mix[8]["tick"]
                and mix[11]["tick"] < toggles[1] < mix[12]["tick"], "switch off and on")
    require(labels(mix) == [("踏步斩", 37), ("上挑斩", 28), ("突刺", 28), ("气刃斩Ⅰ", 48), ("袈裟斩", 34),
            ("气刃斩Ⅰ", 22), ("气刃斩Ⅰ", 48), ("气刃突刺", 20), ("速攻击❶", 31), ("速攻击❷", 31),
            ("速攻击❸", 31), ("速攻击❹", 42), ("踏步斩", 19)], "112 clip sword guide and native switch")
    require(mix[-1]["amount"] == 0 and mix[-1]["end"] == 1 and
            sum(e["amount"] for e in mix) == 419, "training HP floor")
    if FULL:
        cwd = (ROOT / "cwd101.log").read_text(encoding="utf-8-sig").split("Stage 112-v102 ")[1]
        require("cwd=game\\KiwamiZH" in cwd and "game\\dinput8.dll" in cwd
                and "game\\D3DCompiler_43.dll" in cwd, "module-relative paths")
        for offset in ("0000c1f0", "0000c620", "003db2a0"):
            require(offset + " D3DCOMPILER_43.dll" in cwd, offset)
        for offset in ("0000b450", "0000be60", "002cda00"):
            require(offset + " LabTemp-" in cwd, offset)
    a, b = tw[4:6]
    require(a["name"] == b["name"] == "速攻击❷" and (a["amount"], b["amount"]) == (59, 89)
            and not a["crit"] and b["crit"] and a["end"] == b["hp"] == 141 and b["end"] == 52,
            "same second strike, normal and critical")
    require(tw[3]["amount"] == tw[3]["hp"] == 23 < float(tw[3]["calc"]) and tw[3]["end"] == 0,
            "overkill suppressed")
    require(labels(tw[8:12]) == [("速攻击❶", 59), ("速攻击❶", 59), ("速攻击❷", 23), ("速攻击❷", 59)]
            and len({e["point"] for e in tw[8:12]}) == 4, "separate physical contacts")
    require(tw[-1]["crit"] and tw[-1]["amount"] == tw[-1]["hp"] == 82 < float(tw[-1]["calc"])
            and tw[-1]["end"] == 0, "critical at low HP with spark effect off")
    zh = read("mixzh102.log", "5608987e", "1920x1080", 11)
    zlog = capture("mixzh102.log")
    require("KiwamiHits 1.0.2 " in zlog and "motionRefs=68" in zlog and
            "glyphs=184 hr=00000000" in zlog and "failed" not in zlog, "translated game")
    if FULL:
        zstage = (ROOT / "zh102-stage.log").read_text(encoding="utf-8-sig")
        zmanifest = (ROOT / "zh102-manifest.log").read_text(encoding="utf-8-sig")
        require("cwd=game\\KiwamiZH\\assets" in zstage and "KiwamiZH-3 1.0.0" in zmanifest
                and "Verified resource slots" in zmanifest, "KiwamiZH assets and real cwd")
        for offset in ("0000c1f0", "0000c620", "003db2a0"):
            require(offset + " D3DCOMPILER_43.dll" in zstage, offset)
        for offset in ("0000b450", "0000be60", "002cda00"):
            require(offset + " LabTemp-" in zstage, offset)
        zls = (ROOT / "lsmixzh102.log").read_text(encoding="utf-8-sig")
        zhits = [(e["tick"], e["tid"], e["clip"], e["mv"], e["hp"], e["end"]) for e in zh if e["clip"] >= 0]
        zref = [tuple(map(int, row)) for row in re.findall(
            r"(?m)^(\d+) t(\d+) f\d+ STRIKE (\d+)\.\d+ .*? mv(\d+) sent1 (\d+) -> (\d+) ", zls)]
        require("start clips=112" in zls and len(zhits) == 10 and zhits == zref, "sword in simplified game")
        toggles = [int(n) for n in re.findall(r"(?m)^(\d+) t\d+ f\d+ sword mode [01]", zls)]
        require(len(toggles) == 2 and zh[8]["tick"] < toggles[0] < zh[9]["tick"] < toggles[1] < zh[10]["tick"],
                "translated sword UI off, native Twisting Slash, sword UI on")
    require(labels(zh) == [("踏步斩", 37), ("上挑斩", 28), ("突刺", 28), ("踏步斩", 37), ("直斩", 28),
            ("逆袈裟斩", 50), ("气刃斩Ⅰ", 48), ("气刃斩Ⅱ", 47), ("气刃大回旋斩", 59),
            ("翻身斩", 31), ("突刺", 26)] and zh[8]["clip"] == 213 and zh[8]["mv"] == 38,
            "translated real round slash, native return and reactivation")
    require(sum(e["amount"] for e in zh) == zh[0]["hp"]-zh[-1]["end"] == 419, "combined run HP total")
    current = en + jp + mix + tw + zh
    require(sum(e["clip"] >= 0 for e in mix + zh) == 20, "compatibility labels")
    require((len(current), sum(bool(e["amount"]) for e in current),
             sum(e["crit"] for e in current if e["amount"])) == (55, 53, 2), "1.0.2 totals")
    detail = "20/20 sword events matched in two runs" if FULL else "20 compatibility events in overlay samples"
    print(f'v1.0.2  {len(current)} contacts, {sum(bool(e["amount"]) for e in current)} positive, '
          f'{sum(e["crit"] for e in current if e["amount"])} critical, {detail}.')


def main():
    global FULL
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--samples", action="store_true", help="Use bundled KiwamiHits samples (default).")
    mode.add_argument("--full", action="store_true", help="Also check private local integration evidence.")
    FULL = cli.parse_args().full
    en = read("en1080.log", "560897f6", "1920x1080", 4)
    jp = read("ja-check.log", "56089783", "1280x720", 68)
    tw = read("tw1080.log", "5608987e", "1920x1080", 29)
    require(labels(en) == labels(jp[:4]) == [
        ("拔刀攻击", 39), ("速攻击❷", 31), ("速攻击❸", 31), ("速攻击❹", 42)], "draw combo")
    require(labels(jp[4:10]) == [("速攻击❶", 31), ("强攻击❷", 47), ("强攻击❸", 62),
            ("翻身斩", 31), ("真空斩", 62), ("真空斩·追击", 43)], "mixed combo and specials")
    require([name for name, _ in labels(jp[12:20])] == list("速攻击"+n for n in "❶❷❸❸❹❹❺❺"),
            "multi-hit dual blades")
    require(("飞燕", 40) in labels(jp) and ("瞬落", 29) in labels(jp), "aerial specials")
    require(labels([e for e in jp if e["action"] == 0]) == [("齐射❸", 11)] * 8,
            "delayed arrows")
    require(labels(tw[1:3]) == [("速攻击❷", 89)] * 2 and tw[1]["point"] != tw[2]["point"]
            and tw[1]["crit"] and tw[2]["crit"], "two critical targets")
    require([(e["part"], e["amount"]) for e in tw if e["tick"] == 6685562] ==
            [(5, 9), (4, 9), (6, 25), (3, 36)], "four mark releases")
    require(sum(e["amount"] for e in tw if e["part"] == 6 and e["tick"] < 6685562) ==
            756 - 621 == 2592 - 2457, "limb and core must not be added")
    require(sum(e["amount"] for e in tw if e["tick"] == 6685562) == 2457 - 2378, "mark total")
    if FULL:
        ls = (ROOT / "ls1080.log").read_text(encoding="utf-8-sig")
        observed = [(e["tick"], e["tid"], e["clip"], e["hp"], e["end"]) for e in tw if e["clip"] >= 0]
        independent = [tuple(map(int, row)) for row in re.findall(
            r"(?m)^(\d+) t(\d+) f\d+ STRIKE (\d+)\.\d+ .*? sent1 (\d+) -> (\d+) ", ls)]
        require(len(observed) == 3 and independent == observed, "KiwamiLS timing, clip and HP")
    require(labels(tw[4:7]) == [("突刺", 80), ("踏步斩", 31), ("踏步斩", 71)], "sword labels")
    if FULL:
        switch = re.search(r"(?m)^(\d+) t\d+ f\d+ sword mode 0", ls)
        require(switch and tw[6]["tick"] < int(switch[1]) < tw[7]["tick"], "sword switch timing")
    require(labels(tw[7:10]) == [("速攻击❶", 59), ("速攻击❷", 59), ("速攻击❸", 11)],
            "native sword switch")
    revision101()
    revision102()
    print("Pass. Damage, multi-hit stages, special moves, delayed shots, two targets, "
          "part-only display and native sword switch.")
    if FULL:
        print("Local integration cross-check passed.")


if __name__ == "__main__":
    main()
