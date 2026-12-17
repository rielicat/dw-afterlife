"""Read-only access to raw MODE2/2352 PlayStation images, and a verifying extractor.

usage: python tools/psxdisc.py <disc-folder> [dw1 dw2 dw3]
"""
import hashlib, json, struct, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RAW = 2352


class Disc:
    def __init__(self, path):
        self.f = open(path, "rb")
        self.sectors = Path(path).stat().st_size // RAW

    def raw(self, lba):
        if not 0 <= lba < self.sectors:
            raise ValueError(f"LBA {lba} is outside the image")
        self.f.seek(lba * RAW)
        return self.f.read(RAW)

    def read(self, lba, size):
        """User data (2048 bytes per sector, Mode 2 Form 1)."""
        out = bytearray()
        for i in range((size + 2047) // 2048):
            out += self.raw(lba + i)[24:2072]
        return bytes(out[:size])

    def has_form2(self, lba, size):
        """True when a file holds streamed (XA/STR) Form 2 sectors."""
        return any(self.raw(lba + i)[18] & 0x20 for i in range((size + 2047) // 2048))

    def files(self):
        """Walk the path table, not the root directory: DW2 and DW3 hide their
        AAA/ tree from the root directory, but list it in the path table."""
        pvd = self.read(16, 2048)
        if pvd[1:6] != b"CD001":
            raise ValueError("no ISO9660 volume")
        table = self.read(struct.unpack_from("<I", pvd, 140)[0],
                          struct.unpack_from("<I", pvd, 132)[0])
        paths, p = [], 0
        while p < len(table) and table[p]:
            n = table[p]
            lba, parent = struct.unpack_from("<IH", table, p + 2)
            name = table[p + 8:p + 8 + n]
            p += 8 + n + (n & 1)
            prefix = "" if not paths else paths[parent - 1] + self._name(name) + "/"
            paths.append(prefix)
            yield from self._dir(lba, prefix)

    @staticmethod
    def _name(raw):
        name = raw.decode("ascii").split(";")[0].rstrip(".")
        if name in ("", "..") or any(c in name for c in '/\\:\0'):
            raise ValueError(f"unsafe file name {name!r}")
        return name

    def _dir(self, lba, prefix):
        size = struct.unpack_from("<I", self.read(lba, 2048), 10)[0]
        data = self.read(lba, size)
        for base in range(0, size, 2048):
            p = base
            while p < base + 2048 and data[p]:
                name = data[p + 33:p + 33 + data[p + 32]]
                l, s = struct.unpack_from("<I4xI", data, p + 2)
                flags = data[p + 25]
                p += data[p]
                if name not in (b"\0", b"\1") and not flags & 2:
                    yield prefix + self._name(name), l, s


def sha1(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        while b := f.read(1 << 22):
            h.update(b)
    return h.hexdigest()


def extract(key, folder):
    game = json.loads((ROOT / "games.json").read_text())[key]
    src = Path(folder) / game["file"]
    if sha1(src) != game["sha1"]:
        raise SystemExit(f"{src}: not the supported disc revision")
    disc, out, manifest = Disc(src), ROOT / "work" / key / "disc", []
    for name, lba, size in disc.files():
        entry = {"path": name, "lba": lba, "size": size}
        if lba + (size + 2047) // 2048 > disc.sectors:
            entry["kind"] = "outside-image"   # dummy entries / CD-DA tracks
        else:
            dst = out / name
            dst.parent.mkdir(parents=True, exist_ok=True)
            if disc.has_form2(lba, size):
                entry["kind"] = "raw2352"     # keep subheaders for XA/STR demuxing
                with open(dst, "wb") as f:
                    for i in range((size + 2047) // 2048):
                        f.write(disc.raw(lba + i))
            else:
                entry["kind"] = "data"
                dst.write_bytes(disc.read(lba, size))
        manifest.append(entry)
    (out.parent / "manifest.json").write_text(json.dumps(manifest, indent=1))
    print(f"{key}: verified; {len(manifest)} files, {sum(e['size'] for e in manifest)/1e6:.1f} MB")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    for k in sys.argv[2:] or ["dw1", "dw2", "dw3"]:
        extract(k, sys.argv[1])
