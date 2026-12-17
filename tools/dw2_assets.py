"""Converts the Digimon that only appear in Digimon World 2 from YOUR unpacked disc, for local use.

    python tools/psxdisc.py <disc folder> dw2
    python tools/dw1_assets.py
    python tools/dw2_assets.py

Output joins the other models in work/cache, which git ignores. It is copyrighted material: never commit or share it.
World 2 only shows its Digimon in battle, so they have no way to walk: their steps are worked out here.
"""
import struct, sys
from pathlib import Path
import numpy as np
from dw1_assets import ROOT, OUT, bleed, enlarge, enlarge_alpha, quaternion

DISC = ROOT / "work/dw2/disc/AAA/4.AAA"
FIRST = 1000                                # their numbers here start at this, so they never clash with World 1's
PAIRS = {0x22: "all", 0x08: "the", 0x45: "can", 0x41: "with"}    # two-byte shorthands of the original text
IDLE, WALK, WEARY_WALK, RUN, SLEEP, HAPPY, FIGHT_WALK, FIGHT_RUN, HURT, HURT_HARD, FALL, GET_UP, ATTACK = 0, 2, 3, 4, 9, 11, 35, 36, 40, 41, 43, 44, 46


def text(b, o):
    out = ""
    while b[o] != 0xFF:
        c = b[o]; o += 1
        if c == 0xF0: out += PAIRS.get(b[o], ""); o += 1
        elif c < 10: out += chr(48 + c)
        elif c < 0x24: out += chr(65 + c - 10)
        elif c < 0x3E: out += chr(97 + c - 0x24)
        else: out += {0xFD: " ", 0x49: "-", 0x56: "'"}.get(c, "")
    return out.strip()


class Data:
    """Names, stages and techniques, from the disc's own tables."""
    def __init__(self):
        d, m, w = [(DISC / f"DATAFILE/{n}.BIN").read_bytes() for n in ("DIGIMNDT", "MODELDAT", "WAZADATA")]
        files = sorted(p for p in (DISC / "MODEL").rglob("M*.BIN"))
        files.sort(key=lambda p: p.name)
        start = struct.unpack_from("<I", m)[0]
        self.names = {int(p.name[1:4]): text(m, struct.unpack_from("<H", m, start + i * 40)[0]) for i, p in enumerate(files) if start + i * 40 + 40 <= len(m)}
        self.files = {int(p.name[1:4]): p for p in files}
        start = struct.unpack_from("<I", w)[0]
        moves = {}
        for p in range(start, len(w) - 67, 68):
            r = struct.unpack_from("<34H", w, p); moves[r[0]] = text(w, r[18])
        self.species = {}
        for p in range(0, len(d) - 17, 18):
            r = d[p:p + 18]; i = r[0] | r[1] << 8
            self.species[i] = (r[4] >> 4, r[4] & 15, [moves[k] for k in r[13:16] if moves.get(k)])


def element(name):
    for i, words in ((0, "fire flame blaze nova heat burn volcan meteor solar pepper"), (4, "ice freeze hail cold subzero snow blizzard water hydro tidal ocean"), (2, "thunder electr lightning bolt shock wing wind tornado sonic"),
                     (5, "cannon blaster missile grenade giga bomb laser pulse ray gear digital"), (6, "poison stench slime party evil junk"), (3, "rock bone earth needle leaf vine ivy flower crystal")):
        if any(x in name.lower() for x in words.split()): return i
    return 1


def close(name): return any(x in name.lower() for x in "claw fist punch tusk horn blade slap whack bite crunch crusher kick saw sword tail smack paw strike pummel hammer drill".split())


class Model:
    def __init__(self, path):
        b = path.read_bytes(); at, _, n = struct.unpack_from("<3I", b); o = struct.unpack_from(f"<{3 * n}I", b, 12)
        depth = struct.unpack_from(f"<{n}i", b, 12 + 12 * n); last = {}; self.parent = []
        for i, d in enumerate(depth): self.parent.append(last[d - 1] if d else -1); last[d] = i
        self.bones, self.mesh = n, []
        turned = lambda a: np.frombuffer(b, "<i2", 3 * struct.unpack_from("<I", b, a)[0], a + 4).reshape(-1, 3)[:, [1, 2, 0]].astype(float)   # bones point along x
        for i in range(n):
            V, N, p, T = turned(o[i]), turned(o[n + i]), o[2 * n + i], []
            for corners, size in ((4, 20), (4, 20), (3, 16), (3, 16)):
                count = struct.unpack_from("<I", b, p)[0]; p += 4
                for k in range(count):
                    r = b[p:p + size]; p += size; pal = struct.unpack_from("<H", r, 4 * corners)[0]
                    c = [(r[j], r[corners + j], r[2 * corners + 2 * j], r[2 * corners + 1 + 2 * j], pal) for j in range(corners)]
                    T.append((c[0], c[1], c[2]))
                    if corners == 4: T.append((c[1], c[3], c[2]))
            self.mesh.append((V, N / 4096, T))
        pal = struct.unpack_from("<I", b, at + 8)[0]; q = at + 8 + pal; w, h = struct.unpack_from("<2H", b, q + 8)
        px = np.frombuffer(b, np.uint8, w * 2 * h, q + 12).reshape(h, w * 2)
        img = np.stack([px & 15, px >> 4], -1).reshape(h, -1); self.high = h; sheets = []
        self.slot = {v: i for i, v in enumerate(sorted({c[4] for _, _, T in self.mesh for f in T for c in f}))}
        for v in self.slot:                                  # the palettes hide in the picture's own last rows
            c = np.frombuffer(px[min(v >> 6, h - 1)].tobytes(), "<u2")[(v & 63) * 16 % w:][:16].astype(int)
            rgba = np.stack([*((c >> k & 31) * 255 // 31 for k in (0, 5, 10)), np.where(c == 0, 0, 255)], -1).astype(np.uint8)
            t = rgba[img]; t[250:] = 0; sheets.append(t)
        self.sheets = sheets
        self.anims = {}
        for letter in "ABFGHIJ":
            p = path.with_name(letter + path.name[1:])
            if p.exists():
                a = self._animation(p.read_bytes())
                if a is not None: self.anims[letter] = a

    def _animation(self, b):
        n = self.bones
        if struct.unpack_from("<2I", b, 4 * n + 8) != (1, 0): return None         # some attacks move extra objects
        tracks = struct.unpack_from(f"<{n}I", b, 4); p = struct.unpack_from("<I", b, 4 + 4 * n)[0]; frames = []
        while p + n <= len(b) and b[p] < 0xFE:
            keys = b[p:p + n]; p += n
            if any(tracks[t] + k * 24 + 24 > len(b) for t, k in enumerate(keys)): return None
            frames.append([np.frombuffer(b, "<i2", 12, tracks[t] + k * 24).astype(float) for t, k in enumerate(keys)])
        if not frames: return None
        f = np.array(frames); M = np.tile(np.eye(4), (*f.shape[:2], 1, 1)); M[..., :3, :3] = f[..., :9].reshape(*f.shape[:2], 3, 3) / 4096; M[..., :3, 3] = f[..., 9:]
        return M

    def world(self, pose):
        W = []
        for b, p in enumerate(self.parent): W.append(W[p] @ pose[b] if p >= 0 else pose[b])
        return W

    def points(self, pose):
        return [V @ w[:3, :3].T + w[:3, 3] if len(V) else np.zeros((0, 3)) for (V, _, _), w in zip(self.mesh, self.world(pose))]


def steps(m, pose, frames, swing):
    """One stride made from the standing pose: whatever reaches the ground swings as legs, whatever hangs at the sides as arms."""
    pts, W = m.points(pose), m.world(pose); every = np.concatenate(pts); top, foot = every[:, 1].min(), every[:, 1].max(); tall = foot - top
    kids = [[c for c, p in enumerate(m.parent) if p == b] for b in range(m.bones)]
    limbs = []
    for b in range(m.bones):
        if kids[b] or not len(pts[b]): continue
        leg = pts[b][:, 1].max() > foot - tall * .1; chain = [b]
        while m.parent[chain[-1]] >= 0 and len(kids[m.parent[chain[-1]]]) == 1: chain.append(m.parent[chain[-1]])
        mid = pts[b].mean(0)
        if abs(mid[0]) > tall * .04 and (leg or foot - mid[1] < tall * .75) and len(chain) > 1: limbs.append((chain, leg, mid))
    legs = [l for l in limbs if l[1]]; middle = np.mean([l[2][2] for l in legs]) if legs else 0; four = len(legs) > 3
    out = []
    for f in range(frames):
        t = 2 * np.pi * f / frames; new = pose.copy(); bob = abs(np.sin(t)) * tall * (.025 if legs else .05)
        for b, p in enumerate(m.parent):
            if p < 0:
                new[b, 1, 3] -= bob
                if not legs: a = .12 * np.sin(t); new[b, :3] = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]]) @ new[b, :3]
        for chain, leg, mid in limbs:
            beat = t + (np.pi if mid[0] > 0 else 0) + (np.pi if leg and four and mid[2] > middle else 0) + (0 if leg else np.pi)
            def turn(b, a):
                P = W[m.parent[b]] if m.parent[b] >= 0 else np.eye(4); L = P[:3, :3].T
                R = np.array([[1, 0, 0], [0, np.cos(a), -np.sin(a)], [0, np.sin(a), np.cos(a)]]); new[b, :3, :3] = L @ R @ P[:3, :3] @ new[b, :3, :3]
            turn(chain[-1], swing * np.sin(beat) * (1 if leg else .6))
            if leg: turn(chain[-2], -swing * 1.1 * max(0, np.cos(beat)))
        out.append(new)
    return np.array(out)


def extra(m):
    """World 2's animations under the numbers World 1 uses, at 20 frames a second."""
    A = {}
    for k, v in m.anims.items(): A[k] = v[np.arange(0, len(v), 1.5 if k in "ABJ" else 2).astype(int)]
    stand = A["A"][0]; out = {IDLE: A["A"]}
    out[WALK] = out[WEARY_WALK] = out[FIGHT_WALK] = steps(m, stand, 16, .45); out[RUN] = out[FIGHT_RUN] = steps(m, stand, 10, .75)
    if "B" in A: out[HURT] = out[HURT_HARD] = A["B"]
    if "J" in A: out[GET_UP] = A["J"]; out[FALL] = out[SLEEP] = A["J"][::-1]
    tall = np.ptp(np.concatenate(m.points(stand))[:, 1]); hop = []
    for f in range(32):
        new = A["A"][f % len(A["A"])].copy(); new[np.array(m.parent) < 0, 1, 3] -= abs(np.sin(np.pi * f / 8)) * tall * .16; hop.append(new)
    out[HAPPY] = np.array(hop)
    for i, k in enumerate("FGHI"):
        if k in A: out[ATTACK + i] = A[k]
    return out


def save(data, idx, scale, grows):
    from PIL import Image
    m = Model(data.files[idx]); level, kind, moves = data.species[idx]; anims = extra(m)
    every = np.concatenate(m.points(anims[IDLE][0])); foot = every[:, 1].max(); size = np.ptp(every, 0) * scale
    Image.fromarray(np.concatenate([np.dstack([np.asarray(enlarge(bleed(t))), enlarge_alpha(t[..., 3])]) for t in m.sheets])).save(OUT / f"models/{FIRST + idx}.png", compress_level=3)
    kind = {0: 1, 1: 2}.get(kind, 3)                       # World 1 counts data, vaccine, virus
    rows, strikes = [], [k for k in range(ATTACK, ATTACK + 4) if k in anims]
    names = moves or ["Digital Strike"]
    for i, k in enumerate(strikes[:2] if len(strikes) > 1 else strikes):     # a plain blow, then its own technique
        n = names[0] if i or len(strikes) == 1 else names[1] if len(names) > 1 else "Strike"
        rows.append((k, 100 + 100 * i, 20 * i, 1 if not i or close(n) else 2, element(n), n))
    out = [struct.pack("<4s32s6i", b"DWM1", data.names[idx].encode()[:31], kind, level + 3, int(np.clip((size[0] + size[2]) * .17, 40, 260)), int(size[1]), m.bones, len(anims)),
           struct.pack("<2i", len(rows), len(grows)), struct.pack(f"<{len(grows)}i", *(FIRST + g if g in data.added else g for g in grows))]
    for a, power, cost, reach, e, n in rows: out.append(struct.pack("<5i32s", a, power, cost, reach, e, n.encode()[:31]))
    h, w = m.high * len(m.sheets), m.sheets[0].shape[1]
    for (V, N, T), p in zip(m.mesh, m.parent):
        out.append(struct.pack("<2i", p, len(T)))
        out.append(np.array([(*V[v] * scale, *N[n % max(1, len(N))], (s + .5) / w, (t + .5 + m.slot[pal] * m.high) / h, 1, 1, 1) for f in T for v, n, s, t, pal in f], "<f4").tobytes())
    for k, A in anims.items():
        out.append(struct.pack("<2i", k, len(A))); R = []
        for f in A:
            for b in range(m.bones):
                at = f[b, :3, 3].copy()
                if m.parent[b] < 0: at[1] -= foot
                R.append((*np.round(at * scale), *(round(x * 16384) for x in quaternion(f[b, :3, :3])), 4096, 4096, 4096))
        out.append(np.clip(np.array(R), -32768, 32767).astype("<i2").tobytes())
    (OUT / f"models/{FIRST + idx}.bin").write_bytes(b"".join(out))
    return data.names[idx]


def known():
    """Names already converted from World 1."""
    out = {}
    for p in (OUT / "models").glob("[0-9][0-9][0-9].bin"):
        b = p.read_bytes(); name = b[4:36].split(b"\0")[0].decode("utf8", "replace"); head = struct.unpack_from("<6i", b, 36)
        if 0 < int(p.stem) and head[5] > 5: out.setdefault(name.lower().replace("-", "").replace(" ", ""), (int(p.stem), *head))
    return out


def prepare():
    data, old = Data(), known(); key = lambda n: n.lower().replace("-", "").replace(" ", "")
    data.added = {i for i in data.species if i in data.files and data.names.get(i) and "mon" in data.names[i].lower() and key(data.names[i]) not in old}
    return data, old, key


def work(job):
    idx, scale, grows = job; data, *_ = prepare()
    try: return save(data, idx, scale, grows)
    except (ValueError, KeyError, IndexError) as e: return f"!{idx} {data.names.get(idx)}: {e!r}"


def main():
    import multiprocessing as mp
    if not (DISC / "DATAFILE").exists(): sys.exit("Unpack your Digimon World 2 disc first: python tools/psxdisc.py <disc folder> dw2")
    if not (OUT / "models/003.bin").exists(): sys.exit("Run tools/dw1_assets.py first")
    data, old, key = prepare(); ratio = []
    for i in data.species:                               # species on both discs tell how the two games' sizes relate
        o = old.get(key(data.names.get(i, "")))
        if o and i in data.files:
            m = Model(data.files[i])
            if "A" in m.anims: ratio.append(o[4] / np.ptp(np.concatenate(m.points(m.anims["A"][0]))[:, 1]))
    scale = float(np.median(ratio)); print(f"size ratio {scale:.3f}, spread {np.percentile(ratio, 10):.3f} to {np.percentile(ratio, 90):.3f}, {len(ratio)} shared")
    jobs = []
    for i in sorted(data.added):
        level, kind, _ = data.species[i]
        ahead = [j for j in sorted(data.species) if data.species[j][0] == level + 1 and data.species[j][1] == kind and (j in data.added or key(data.names.get(j, "")) in old)]
        ahead.sort(key=lambda j: abs(j - i)); jobs.append((i, scale, [j if j in data.added else old[key(data.names[j])][0] for j in ahead[:3]]))
    with mp.Pool(max(1, mp.cpu_count() - 2)) as pool: done = pool.map(work, jobs)
    for d in done:
        if d.startswith("!"): print("skipped", d[1:])
    print(f"{sum(not d.startswith('!') for d in done)} of {len(jobs)} World 2 Digimon added")


if __name__ == "__main__": main()
