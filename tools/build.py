"""Builds the game folder from the two original discs, reading the ISO images directly (no mounting).

    python tools/build.py [--en EN.iso] [--it IT.iso] [--out game]

Layout written:
    game/bugs_en.exe, game/bugs_it.exe   the original executables, unchanged
    game/data/common/                   files identical on both discs
    game/data/en/, game/data/it/        files that differ or exist on one disc only
The port's ddraw.dll resolves every game file through data/<language> first, then data/common.
"""
import argparse
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_EN = ROOT / "abugslife" / "A Bug's Life versione inglese" / "A_Bugs_Life.iso"
DEFAULT_IT = ROOT / "abugslife" / "A Bug's Life versione italiana" / "BUGS_PC.iso"
SECTOR = 2048
GAME_DIR = "pc/bugs/cd/"
# Leftovers of the developers' tools on the discs: never loaded by the game.
SKIP_SUFFIXES = {".exe", ".dll", ".log", ".001"}


class Iso:
    """Minimal ISO 9660 reader with Joliet names when present."""

    def __init__(self, path):
        self.f = open(path, "rb")
        root = None
        for lba in range(16, 64):
            vd = self.read(lba, SECTOR)
            if vd[0] == 255:
                break
            if vd[1:6] != b"CD001":
                raise ValueError(f"{path}: not an ISO 9660 image")
            if vd[0] == 1 and root is None:
                root, self.joliet = vd[156:190], False
            elif vd[0] == 2 and vd[88:91] in (b"%/@", b"%/C", b"%/E"):
                root, self.joliet = vd[156:190], True
        if root is None:
            raise ValueError(f"{path}: no volume descriptor")
        self.files = {}
        self._walk(struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0], "")

    def read(self, lba, size):
        self.f.seek(lba * SECTOR)
        return self.f.read(size)

    def _walk(self, lba, size, prefix):
        data = self.read(lba, size)
        pos = 0
        while pos < len(data):
            n = data[pos]
            if n == 0:  # records do not cross sectors: skip to the next one
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            rec = data[pos:pos + n]
            pos += n
            extent, length, flags, name_len = struct.unpack_from("<I", rec, 2)[0], struct.unpack_from("<I", rec, 10)[0], rec[25], rec[32]
            raw = rec[33:33 + name_len]
            if raw in (b"\0", b"\1"):
                continue
            name = raw.decode("utf-16-be") if self.joliet else raw.decode("ascii")
            name = name.split(";")[0].rstrip(".")
            if flags & 2:
                self._walk(extent, length, prefix + name + "/")
            else:
                self.files[(prefix + name).lower()] = (prefix + name, extent, length)

    def data(self, key):
        _, lba, length = self.files[key]
        return self.read(lba, length)


def game_files(iso):
    """lower-case path relative to pc/bugs/cd -> (path as on the disc, ISO key)"""
    out = {}
    for key, (name, _, _) in iso.files.items():
        if key.startswith(GAME_DIR) and Path(key).suffix not in SKIP_SUFFIXES:
            out[key[len(GAME_DIR):]] = (name[len(GAME_DIR):], key)
    return out


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.stat().st_size != len(data) or path.read_bytes() != data:
        path.write_bytes(data)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--en", type=Path, default=DEFAULT_EN)
    ap.add_argument("--it", type=Path, default=DEFAULT_IT)
    ap.add_argument("--out", type=Path, default=ROOT / "game")
    args = ap.parse_args()

    discs = {"en": Iso(args.en), "it": Iso(args.it)}
    files = {lang: game_files(iso) for lang, iso in discs.items()}
    out = args.out
    for lang, iso in discs.items():
        write(out / f"bugs_{lang}.exe", iso.data("bugs.exe"))

    counts = {"common": 0, "en": 0, "it": 0}
    for rel in sorted(set(files["en"]) | set(files["it"])):
        blobs = {lang: discs[lang].data(files[lang][rel][1]) for lang in discs if rel in files[lang]}
        if len(blobs) == 2 and blobs["en"] == blobs["it"]:
            write(out / "data" / "common" / rel, blobs["en"])
            counts["common"] += 1
        else:
            for lang, blob in blobs.items():
                write(out / "data" / lang / rel, blob)
                counts[lang] += 1
    print(f"{out}: {counts['common']} common files, {counts['en']} English, {counts['it']} Italian")
    for lang in discs:
        print(f"bugs_{lang}.exe md5 {hashlib.md5((out / f'bugs_{lang}.exe').read_bytes()).hexdigest()}")


if __name__ == "__main__":
    sys.exit(main())
