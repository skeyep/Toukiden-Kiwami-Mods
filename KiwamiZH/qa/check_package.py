"""Read a KiwamiZH package without installing or running it. Python 3.11+."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import struct
import zipfile


def check(ok, message):
    if not ok:
        raise ValueError(message)


def inspect(path, reference):
    names = {
        "安装简中.cmd", "README.txt", "tools/KiwamiZH.kzd", "tools/KiwamiZH.exe",
        "tools/licenses/Fonts.txt", "tools/licenses/OFL.txt", "tools/检查简中.cmd",
        "tools/深度检查.cmd", "tools/启用简中.cmd", "tools/禁用简中.cmd", "tools/卸载简中.cmd"
    }
    records = reference["resources"]
    with zipfile.ZipFile(path) as z:
        check(len(z.namelist()) == len(names) and set(z.namelist()) == names, "unexpected package contents")
        check(z.getinfo("tools/KiwamiZH.kzd").file_size == reference["bytes"], "delta size")
        check(not z.testzip(), "ZIP checksum")
        with z.open("tools/KiwamiZH.kzd") as data:
            check(hashlib.file_digest(data, "sha256").hexdigest() == reference["patch"], "delta checksum")
        with z.open("tools/KiwamiZH.kzd") as data, gzip.GzipFile(fileobj=data) as raw:
            check(raw.read(8) == b"KZLD0003", "delta signature")
            check(int.from_bytes(raw.read(4), "little") == len(records), "resource count")
            for expected in records:
                slot, _, size, _, _ = struct.unpack("<IQIII", raw.read(24))
                check(slot == expected["slot"] and size == expected["size"], f"slot {slot}")
                check(raw.read(32).hex() == expected["before"], f"original slot {slot}")
                check(raw.read(32).hex() == expected["sha"], f"changed slot {slot}")
                left, changed = size, 0
                while left:
                    part = raw.read(min(1024**2, left))
                    check(part, f"truncated slot {slot}")
                    changed += len(part) - part.count(0)
                    left -= len(part)
                check(changed == expected["diff"], f"delta length for slot {slot}")
            check(not raw.read(1), "trailing delta data")
        print(f"{path.name} verified {len(names)} files and {len(records)} slots, patch {reference['patch']}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("packages", type=Path, nargs="+")
    cli.add_argument("--reference", type=Path, default=Path(__file__).with_name("release-1.0.0.json"))
    args = cli.parse_args()
    for archive in args.packages:
        inspect(archive, json.loads(args.reference.read_text("utf-8")))
