"""Converts the stages of Digimon World 3 from YOUR unpacked disc into maps the game reads locally.

    python tools/psxdisc.py <disc folder> dw3
    python tools/dw1_assets.py
    python tools/dw2_assets.py
    python tools/dw3_assets.py

Output joins the other maps in work/cache, which git ignores. It is copyrighted material: never commit or share it.

A stage is drawn flat, seen from 30 degrees above. Here it is laid on the ground under a camera so far away that the
difference does not show, so the same code can stand 3D characters in it as in World 1's scenery.
"""
import math, re, struct, sys
from pathlib import Path
import numpy as np
from dw1_assets import ROOT, OUT, bleed, enlarge, enlarge_alpha, layered

DISC = ROOT / "work/dw3/disc/AAA"
FIRST = 3000                              # stage 200 becomes map 3200
HD = 2
PIXELS, UNITS, CELL = 28, 150, .5         # painted pixels and World 1 units in a metre, metres in a square
FAR = 400 * UNITS                         # how far away the camera stands
LENS = FAR * PIXELS / UNITS
OVERLAY, STAGE = 0x800A4CA4, 0x800990B4   # where a stage's program is loaded, and the record it fills in
PARK, TRAINING = 330, 112                 # Central Park's training building leads to World 1's training ground
OPEN, BLOCKED, EXIT = 0, 128, 64


def unpack(b, o=0):
    """Runs and literals: a control byte with the top bit set repeats the next byte."""
    if b[o:o + 4] != b"RLEN": return b[o:]
    end = min(len(b), o + 8 + struct.unpack_from("<I", b, o + 4)[0]); o += 8; out = bytearray()
    while o < end:
        c = b[o]; o += 1
        if c & 128: out += bytes([b[o]]) * (c & 127); o += 1
        else: out += b[o:o + c]; o += c
    return bytes(out)


def rgba(words, glow=False):
    """Colour 0 is clear. With `glow`, colours that carry the light bit get half alpha: they are added to what is behind."""
    v = np.asarray(words).astype(np.uint32)
    return np.stack([*((v >> s & 31) * 255 // 31 for s in (0, 5, 10)), np.where(v == 0, 0, np.where(glow & (v >= 0x8000), 128, 255))], -1).astype(np.uint8)


def picture(b, o):
    """A TIM: palette words (or None) and bytes of the image."""
    flags = struct.unpack_from("<I", b, o + 4)[0]; o += 8; pal = None
    if flags & 8:
        size, _, _, w, h = struct.unpack_from("<I4H", b, o); pal = np.frombuffer(b, "<u2", w * h, o + 12).reshape(h, w); o += size
    _, _, _, w, h = struct.unpack_from("<I4H", b, o)
    return pal, np.frombuffer(b, np.uint8, w * 2 * h, o + 12).reshape(h, w * 2)


def tree(b, base, end):
    """A byte for every pixel of the stage, stored as blocks of blocks."""
    o = struct.unpack_from("<6I", b, base); w, h = b[base + 24], b[base + 25]
    def level(k, L):
        n = int(L[-1].max()) + 1
        if k == 5: return L if n * 64 <= end - base - o[5] + 63 else None
        for kind, size in (("<u2", 8), ("u1", 4)):       # indices are as wide as they need to be
            if n * size <= o[k + 1] - o[k] < n * size + 4:
                r = level(k + 1, L + [np.frombuffer(b, kind, n * 4, base + o[k]).reshape(n, 4)])
                if r: return r
    for kind, size in (("<u2", 2), ("u1", 1)):
        if w * h and w * h * size <= o[1] - 26 < w * h * size + 4:
            L = level(1, [np.frombuffer(b, kind, w * h, base + 26)])
            if L: break
    else: return None
    n = int(L[4].max()) + 1; blocks = np.frombuffer(b[base + o[5]:base + o[5] + n * 64].ljust(n * 64, b"\0"), np.uint8).reshape(n, 8, 8)
    for k in (4, 3, 2, 1):
        q = blocks[L[k]]; blocks = np.concatenate([np.concatenate([q[:, 0], q[:, 1]], 2), np.concatenate([q[:, 2], q[:, 3]], 2)], 1)
    return np.concatenate([np.concatenate(list(blocks[L[0][y * w:y * w + w]]), 1) for y in range(h)])


class Stage:
    def __init__(self, idx):
        self.index = idx; field = DISC / f"DAT/FIELD/STAGE/S{idx}"
        self._layers((DISC / f"DAT/Z_STAGE/S{idx}PACK.BIN").read_bytes())
        self._tables((DISC / f"PRO/WSTAG{idx}.PRO").read_bytes())
        self._maps(Path(f"{field}TMPK.BIN").read_bytes())
        self._sheets(Path(f"{field}MASK.BIN").read_bytes())

    def _layers(self, b):
        n, self.cols, self.rows, slot = struct.unpack_from("<4I", b); w, h = self.cols * 128, self.rows * 128
        self.w, self.h = w, h; self.layers = [np.zeros((h + 2, w + 2, 4), np.uint8) for _ in range(3)]     # walk plane, front, behind
        for i in range(min(n, self.cols * self.rows)):
            d = unpack(b[0x800 + i * slot:0x800 + (i + 1) * slot])
            if len(d) < 16: continue
            at = struct.unpack_from("<I", d)[0]
            if at + 20 > len(d) or struct.unpack_from("<I", d, at)[0] != 16: continue
            pal, img = picture(d, at); pal = rgba(pal.reshape(-1)); p = 4
            for layer in self.layers:
                count = struct.unpack_from("<I", d, p)[0]; p += 4
                for k in range(count):
                    x, y, u, v, rw, rh = struct.unpack_from("<6H", d, p); p += 12
                    t = pal[img[v:v + rh, u:u + rw]]; X, Y = i % self.cols * 128 + x, i // self.cols * 128 + y
                    to = layer[Y:Y + t.shape[0], X:X + t.shape[1]]; t = t[:to.shape[0], :to.shape[1]]; on = t[..., 3] > 0; to[on] = t[on]
        self.layers = [l[:h, :w] for l in self.layers]

    def _tables(self, b):
        """The stage's own setup code says where its lists are: follow the constants it stores."""
        R, S = {0: 0}, {}
        for p in range(0, min(len(b), 0x3000), 4):
            w = struct.unpack_from("<I", b, p)[0]; op, rs, rt, v = w >> 26, w >> 21 & 31, w >> 16 & 31, w & 0xFFFF; signed = v - 65536 if v & 0x8000 else v
            if op == 15: R[rt] = v << 16
            elif op == 9 and rt: R[rt] = R.get(rs, 0) + signed
            elif op == 13 and rt: R[rt] = R.get(rs, 0) | v
            elif op == 43 and R.get(rs) == STAGE: S[v] = R.get(rt, 0)
            elif w == 0x03E00008 and 0x10 in S: break
        self.objects, self.ways = [], []
        p = S.get(0x10, 0) - OVERLAY
        while 0 < p <= len(b) - 18:
            e = struct.unpack_from("<9H", b, p); p += 18
            if not e[0] and not e[1]: break
            self.objects.append(e)
        p = S.get(0x14, 0) - OVERLAY
        while 0 < p <= len(b) - 24:
            e = struct.unpack_from("<12H", b, p); p += 24
            if not 0 < e[4] < 15: break
            self.ways.append(dict(kind=e[4], to=e[5], x=e[6], y=e[7]))

    def _maps(self, b):
        parts = sorted(o for o in struct.unpack_from(f"<{struct.unpack_from('<I', b)[0] // 4}I", b) if o); ends = parts[1:] + [len(b)]
        grids, self.rects, self.frames = [], [], {}
        for o, end in zip(parts, ends):
            first = struct.unpack_from("<I", b, o)[0]
            if first == 24:
                g = tree(b, o, end)
                if g is not None: grids.append(g)
            elif first >= 12 and first % 4 == 0 and not self.frames:
                T = struct.unpack_from(f"<{first // 4}I", b, o)
                self.rects = [struct.unpack_from("<7H", b, o + j) for j in range(T[0], T[1] - 13, 14)]
                for k, name in enumerate(b[o + T[1]:o + T[2]]):
                    if name == 255 or k + 2 >= len(T): break
                    p = o + T[k + 2]; n = struct.unpack_from("<H", b, p)[0]
                    self.frames[name] = [struct.unpack_from("<Hhh", b, p + 6 + j * 6) for j in range(n)]
        blank = np.zeros((self.h, self.w), np.uint8); zones = [g for g in grids if (g > 31).any()]
        rest = sorted((g for g in grids if not (g > 31).any()), key=lambda g: ((g > 0) & (g < 32)).sum())
        self.wild = len(rest) > 1                       # a third map splits the stage into areas with their own wild Digimon
        fit = lambda g: np.pad(g[:self.h, :self.w], ((0, max(0, self.h - g.shape[0])), (0, max(0, self.w - g.shape[1]))))
        self.walk, self.zones = [fit(g) for g in ((rest or [blank])[0], (zones or [blank])[0])]
        self.floor = (self.walk > 0) & (self.walk < 32)

    def _sheets(self, b):
        self.sheets = []
        for o in struct.unpack_from(f"<{struct.unpack_from('<I', b)[0] // 4}I", b):
            if o:
                d = unpack(b, o)
                if struct.unpack_from("<I", d)[0] == 16: self.sheets.append(picture(d, 0))

    def sprite(self, name):
        """One frame: several cut-outs put together. Returns the picture and where its corner goes."""
        parts = []
        for i, x, y in self.frames[name]:
            u, v, w, h, cx, cy, deep = self.rects[i]
            if deep:
                img = self.sheets[u // 128][1][v:v + h, u % 128:u % 128 + w]; pal = self.sheets[0][0][cy - 256]
            else:
                page = self.sheets[u // 256][1]; img = np.stack([page & 15, page >> 4], -1).reshape(page.shape[0], -1)[v:v + h, u % 256:u % 256 + w]
                pal = self.sheets[0][1][cy].copy().view("<u2")[cx:cx + 16]        # small palettes hide in the first picture
            parts.append((rgba(pal, True)[img], x, y))
        x0, y0 = min(x for _, x, _ in parts), min(y for *_, y in parts)
        out = np.zeros((max(y + t.shape[0] for t, _, y in parts) - y0, max(x + t.shape[1] for t, x, _ in parts) - x0, 4), np.uint8)
        for t, x, y in reversed(parts):
            to = out[y - y0:y - y0 + t.shape[0], x - x0:x - x0 + t.shape[1]]; on = t[..., 3] > 0; to[on] = t[on]
        return out, x0, y0


# ---- the distant camera. World: x right, y down, z into the screen, zero in the middle of the stage ----

S30, C30 = .5, math.sqrt(3) / 2
def ground(s, px, py):
    """Painted pixel to a point on the ground."""
    X, Y = (px - s.w / 2) / LENS, (py - s.h / 2) / LENS
    ry, rz = Y * C30 + S30, -Y * S30 + C30; t = FAR * S30 / ry
    return X * t, -FAR * C30 + rz * t
def pixel(s, x, z):
    d = z + FAR * C30; depth = FAR * S30 * S30 + d * C30
    return s.w / 2 + x * LENS / depth, s.h / 2 + (FAR * S30 * C30 - d * S30) * LENS / depth


# ---- what is where ----

def stages():
    """Stage numbers inside the game count the files in order; second visits have their own numbers."""
    files = sorted(int(p.name[1:4]) for p in (DISC / "DAT/FIELD/STAGE").glob("S*TMPK.BIN")); first, second = [], []
    for i in files: (second if i - 1 in first else first).append(i)
    ids = {0x200 + k: i for k, i in enumerate(first[:0x70])}; ids.update({0x270 + k: i for k, i in enumerate(second)})
    ids.update({0x270 + len(second) + k: i for k, i in enumerate(first[0x70:])})
    return ids, first


def names(first):
    """The disc lists place names in stage order, from Central Park on without a gap."""
    b = (DISC / "DAT/COUNTRY/USA/USSTNAME.BIN").read_bytes(); top = struct.unpack_from("<2I", b)
    def read(o):
        out = ""
        while b[o]:
            c = b[o]; o += 1
            out += chr(65 + c - 14) if 14 <= c < 0x28 else chr(97 + c - 0x28) if 0x28 <= c < 0x42 else chr(48 + c - 4) if 4 <= c < 14 else " "
        return re.sub(r"\s+", " ", out).replace(" Fs ", "'s ").strip()
    heads = struct.unpack_from(f"<{top[0] // 4}I", b); L = [read(o) for o in heads[1:]] + [read(o) for o in struct.unpack_from(f"<{(heads[1] - heads[0]) // 4}I", b, heads[0])]
    # `heads` lists the first places and ends where the text begins
    L = [n for n in L if n]; at, park = L.index("Central Park"), first.index(PARK)
    out = {i: L[at + k] for k, i in enumerate(first[park:park + 86]) if at + k < len(L)}
    for i in first[:park]: out[i] = L[0]
    for i, n in list(out.items()): out.setdefault(i + 1, n)
    return out


INDOORS = "Inn Hall House Duct Room Dungeon Tower Sewers Pit Factory Maze Catacomb Shrine Ruins Cave Storage Dome Stairs Lake Mine Gym Weapons Chamber Reliability".split()
STATIONS = [(410, 440)]                   # the train from the east to the south
OUTSIDE = {200, 201, 202, 203, 205, 206, 218, 219, 250, 251}      # the open parts of the city
TASTE = [("Desert Badland Valley Oasis", {0, 3}), ("Snow Freeze Ice Lake Mountain", {4, 2}), ("Forest Park Prairie Jungle Maze", {3, 1, 2}), ("Beach Cape Bay Island", {4, 1}),
         ("Swamp Grave Sewers Catacomb", {6, 1}), ("Factory Duct Circuit Dungeon Mine Kulon", {5, 0})]


def species():
    """Everything that can fight: number, stage of life, elements."""
    out = []
    for p in sorted((OUT / "models").glob("*.bin")):
        b = p.read_bytes(); _, level, _, _, _, anims, moves, grows = struct.unpack_from("<8i", b, 36); i = int(p.stem); name = b[4:36].split(b"\0")[0].decode("utf8", "replace")
        if (3 <= i < 180 or i >= 1000) and 2 <= level <= 6 and moves and anims > 10 and name.lower().endswith("mon"):
            at = 68 + 4 * grows; out.append((i, level, {struct.unpack_from("<i", b, at + k * 52 + 16)[0] for k in range(moves)}, name))
    seen, only = set(), []
    for s in out:
        if s[3] not in seen: seen.add(s[3]); only.append(s)
    return only


def roster(st, name, order, known):
    """Who lives here: kinds that suit the place, stronger the further the story goes."""
    idx = st.index
    if not st.wild: return []
    rng = np.random.default_rng(idx); strength = 2 + int(max(order, 12) * .42 if order < 0 else order * .42) + (20 if idx % 5 else 0)
    stage = [(3, 2), (3, 4), (4, 3), (4, 5), (5, 4), (5, 6), (6, 5)][min(6, strength // 7)]
    likes = next((e for words, e in TASTE if any(w in name for w in words.split())), set()); out = []
    for level, n in zip(stage, (4, 2)):
        pool = [s for s in known if s[1] == level]; weight = np.array([3. if s[2] & likes else 1. for s in pool])
        out += [(pool[k][0], strength) for k in rng.choice(len(pool), min(n, len(pool)), False, weight / weight.sum())]
    return out


def squares(st, links):
    """The stage in squares: open, blocked, or a way out; also which ways are too thin to have one."""
    side = 2 * int(math.ceil(max(st.w / PIXELS, st.h / PIXELS * 2) * 1.06 / CELL / 2)); grid = np.full((side, side), BLOCKED, np.uint8)
    c = (np.arange(side) - side / 2 + .5) * CELL * UNITS; off = np.array([-.3, 0, .3]) * CELL * UNITS
    hits, votes = np.zeros((side, side)), {}
    for dx in off:
        for dz in off:
            px, py = pixel(st, c[None, :] + dx, -(c[:, None] + dz)); X, Y = np.floor(np.broadcast_to(px, grid.shape)).astype(int), np.floor(np.broadcast_to(py, grid.shape)).astype(int)
            ok = (X >= 0) & (Y >= 0) & (X < st.w) & (Y < st.h); X, Y = np.clip(X, 0, st.w - 1), np.clip(Y, 0, st.h - 1)
            f = st.floor[Y, X] & ok; hits += f
            for n, z, box in links: votes[n] = votes.get(n, 0) + (f & ((st.zones[Y, X] & 31) == z) & (st.zones[Y, X] > 31) if box is None else f & (abs(X - box[0]) < box[2]) & (abs(Y - box[1]) < box[3]))
    grid[hits >= 5] = OPEN
    for n, v in votes.items(): grid[v >= 3] = EXIT + n
    return grid


def cell(s, side, px, py):
    x, z = ground(s, px, py); return int(-z / UNITS / CELL + side / 2), int(x / UNITS / CELL + side / 2)
def settle(s, grid, at):
    """The nearest open square to a painted pixel, as a painted pixel."""
    r, c = cell(s, len(grid), *at); ys, xs = np.nonzero(grid == OPEN)
    if not len(ys): return at
    k = ((ys - r) ** 2 + (xs - c) ** 2).argmin(); side = len(grid)
    if (ys[k], xs[k]) == (r, c): return at
    x, y = pixel(s, (xs[k] - side / 2 + .5) * CELL * UNITS, -(ys[k] - side / 2 + .5) * CELL * UNITS); return round(float(x)), round(float(y))


def walkable(grid, start):
    """Every square one can walk to."""
    seen, todo = {start}, [start]
    while todo:
        r, c = todo.pop()
        for q in ((r + 1, c), (r - 1, c), (r, c + 1), (r, c - 1)):
            if q not in seen and 0 <= q[0] < len(grid) and 0 <= q[1] < len(grid) and grid[q] < BLOCKED: seen.add(q); todo.append(q)
    return seen


def connect(S, links, arrivals, here, start, rails):
    """The original opens its world with story events and field moves that are not in our game. So that no place stays
    sealed, add a crossing wherever a floor with a way to somewhere new is cut off, and then the `rails` between stages."""
    grids, floors, seen, todo, added = {i: squares(s, links[i]) for i, s in S.items()}, {i: set() for i in S}, set(), [(start, None)], 0
    def add(i, at, to, land):
        """A way out at a painted spot of stage i that leads to a painted spot of stage `to`."""
        if len(here[i]) > 31: return False
        if land not in arrivals[to]: arrivals[to].append(land)
        n = len(here[i]); links[i].append((n, 0, (*at, 20, 10))); here[i].append((FIRST + to, arrivals[to].index(land))); grids[i] = squares(S[i], links[i]); return True
    def spot(i, q): side = len(grids[i]); x, y = pixel(S[i], (q[1] - side / 2 + .5) * CELL * UNITS, -(q[0] - side / 2 + .5) * CELL * UNITS); return round(float(x)), round(float(y))
    def explore():
        while todo:
            i, at = todo.pop()
            if i not in S or (i, at) in seen or not (grids[i] == OPEN).any(): continue
            seen.add((i, at)); q = cell(S[i], len(grids[i]), *settle(S[i], grids[i], at or (S[i].w / 2, S[i].h / 2)))
            if q not in floors[i]: floors[i] |= walkable(grids[i], q)
            for n in {int(grids[i][q]) - EXIT for q in floors[i] if grids[i][q] >= EXIT}:
                to, k = here[i][n]
                if to - FIRST in S: todo.append((to - FIRST, arrivals[to - FIRST][k]))
    while True:
        explore(); best = None
        for i in S:
            if not floors[i]: continue
            for n, (to, _) in enumerate(here[i]):
                if to - FIRST not in S or floors[to - FIRST]: continue
                ends = [tuple(map(int, q)) for q in np.argwhere(grids[i] == EXIT + n)]
                if not ends or ends[0] in floors[i]: continue
                far = np.array(sorted(q for q in walkable(grids[i], ends[0]) if grids[i][q] == OPEN)); near = np.array(sorted(q for q in floors[i] if grids[i][q] == OPEN))
                if not len(far) or not len(near): continue
                gap = [((near - f) ** 2).sum(1) for f in far]; a = min(range(len(far)), key=lambda k: gap[k].min()); d = float(gap[a].min()) ** .5
                if best is None or d < best[0]: best = d, i, spot(i, near[gap[a].argmin()]), spot(i, far[a])
        if best:
            _, i, a, b = best
            if not (add(i, a, i, b) and add(i, b, i, a)): break
            added += 1; todo.append((i, b)); continue
        line = next(((a, b) for a, b in rails if a in S and b in S and floors[a] and not floors[b] and (grids[b] == OPEN).any()), None)
        if not line: break
        a, b = line; middle = lambda i, f: spot(i, min((q for q in f if grids[i][q] == OPEN), key=lambda q: sum((q[k] - sum(p[k] for p in f) / len(f)) ** 2 for k in (0, 1))))
        at = middle(a, floors[a]); to = middle(b, walkable(grids[b], cell(S[b], len(grids[b]), *settle(S[b], grids[b], arrivals[b][0] if arrivals[b] else (S[b].w / 2, S[b].h / 2)))))
        if not (add(a, at, b, to) and add(b, to, a, at)): break
        added += 1; todo.append((b, to)); print(f"  added a way between stages {a} and {b}")
    return added, [i for i in S if not floors[i]]


def save(job):
    from PIL import Image
    idx, name, order, links, arrivals, here = job; st = Stage(idx); sky = not any(w in name for w in INDOORS) and (order != -1 or idx in OUTSIDE)
    # painted ground: what lies behind, then the walk plane, then everything flat that does not move
    base = np.zeros((st.h, st.w, 3), np.uint8)
    def put(to, t, x=0, y=0, tint=None):
        x1, y1 = max(0, x), max(0, y); t = t[y1 - y:, x1 - x:]; d = to[y1:y1 + t.shape[0], x1:x1 + t.shape[1]]; t = t[:d.shape[0], :d.shape[1]]
        on, glow = t[..., 3] > 0, t[..., 3] == 128; c = t[..., :3] if tint is None else (t[..., :3] * tint * .6 + np.array(tint) * 80).astype(np.uint8)
        c = np.where(glow[..., None], np.minimum(255, d.astype(int) + c), c).astype(np.uint8); d[on] = c[on]
    water = np.array([.22, .47, .72]) if idx < 220 and name.startswith("Asuka") else None      # the city's bed lies under its moat
    put(base, st.layers[2], tint=water); put(base, st.layers[0]); moving = []
    for e in st.objects:
        kind, low, mode = e[1] >> 8 & 14, e[2] & 255, e[2] >> 8; run = [low]
        if low not in st.frames or e[5] >= st.w or e[6] >= st.h: continue
        if mode == 1 and e[3] >> 8 > (e[3] & 255): run = [k for k in range(e[3] & 255, (e[3] >> 8) + 1) if k in st.frames] or run
        if len(run) == 1 and kind in (2, 6): t, x, y = st.sprite(low); put(base, t, e[5] + x, e[6] + y)
        else: moving.append((kind, e, run))
    whole = base.copy(); put(whole, st.layers[1]); front = st.layers[1][..., 3]
    hidden = (front > 0) & (st.layers[0][..., 3] == 0) & (st.layers[2][..., 3] == 0); base[hidden] = whole[hidden]      # no dark seam where the front layer ends
    big = enlarge(base, HD, 45); big.save(OUT / f"maps/{FIRST + idx}_0.jpg", quality=93)
    if front.any(): Image.fromarray(layered(np.asarray(enlarge(whole, HD, 45)), enlarge_alpha(front, HD), np.zeros((st.h * HD, st.w * HD), np.uint8), 0)).save(OUT / f"maps/{FIRST + idx}_f.png", compress_level=3)
    pieces, sprites = [], []
    for kind, e, run in moving:
        shots = [st.sprite(k) for k in run]; x0, y0 = min(x for _, x, _ in shots), min(y for *_, y in shots)
        w, h = max(x + t.shape[1] for t, x, _ in shots) - x0, max(y + t.shape[0] for t, _, y in shots) - y0; G = 2
        for t, x, y in shots:
            full = np.zeros((h + 2 * G, w + 2 * G, 4), np.uint8); full[y - y0 + G:y - y0 + G + t.shape[0], x - x0 + G:x - x0 + G + t.shape[1]] = t
            rgb = np.asarray(enlarge(bleed(full), HD, 45)); solid, glow = [enlarge_alpha(np.where(full[..., 3] == k, 255, 0), HD) for k in (255, 128)]; sprites.append(layered(rgb, solid, glow, 1))
        line = e[7] or e[6] + y0 + h                              # characters below this line stand in front of it
        at = (0, 10000, 0) if kind in (2, 6) else (0, 0, ground(st, st.w / 2, min(line, st.h * 2))[1])
        pieces.append((e[5] + x0 - G, e[6] + y0 - G, w + 2 * G, h + 2 * G, at, {2: 10, 6: 10, 4: 11}.get(kind, 12), len(shots), max(2, round(e[4] * 2 / 3))))
    W, H, boxes, x, y, row = 2048, 4, [None] * len(sprites), 0, 0, 0
    for i in sorted(range(len(sprites)), key=lambda i: -sprites[i].shape[0]):
        h, w = sprites[i].shape[:2]; W = max(W, w)
        if x + w > W: x, y, row = 0, y + row + 2, 0
        boxes[i] = (x, y, w, h); x += w + 2; row = max(row, h); H = max(H, y + row)
    if sprites:
        sheet = np.zeros((H, W, 4), np.uint8)
        for s, (x, y, w, h) in zip(sprites, boxes): sheet[y:y + h, x:x + w] = s
        Image.fromarray(sheet).save(OUT / f"maps/{FIRST + idx}_0p.png", compress_level=3)
    grid = squares(st, links); side = len(grid); doors = []
    for n in range(max(len(here), len(arrivals), 1)):
        x, z = ground(st, *settle(st, grid, arrivals[n] if n < len(arrivals) else arrivals[0] if arrivals else (st.w / 2, st.h / 2)))
        doors.append((round(x), 0, round(z), 0, *(here[n] if n < len(here) else (-1, 0))))
    people = roster(st, name, order, species())
    out = [struct.pack("<4s32s", b"DWP2", name.encode()[:31]), struct.pack("<5i", st.w, st.h, 1, len(pieces), len(people)),
           struct.pack("<7f", 0, -FAR * S30, -FAR * C30, 0, 0, 0, LENS), np.ones(9, "<f4").tobytes(), struct.pack("<if3i", side, CELL, len(doors), bool(sky), bool(front.any()))]
    out += [struct.pack("<6i", *d) for d in doors] + [grid.tobytes()] + [struct.pack("<2i", *p) for p in people]; i = 0
    for x, y, w, h, at, kind, n, time in pieces:
        out.append(struct.pack("<4i3f2i", x, y, w, h, *at, kind, n))
        for _ in range(n):
            bx, by, bw, bh = boxes[i]; i += 1; out.append(struct.pack("<i4f", time, bx / W, by / H, (bx + bw) / W, (by + bh) / H))
    (OUT / f"maps/{FIRST + idx}.bin").write_bytes(b"".join(out))
    return idx, name, int((grid < BLOCKED).sum()), [n for n, *_ in links if not (grid == EXIT + n).any()], len(people)


def light(idx):
    """Only the tables and walk maps, for working out how stages connect."""
    s = Stage.__new__(Stage); s.index = idx; f = DISC / f"DAT/Z_STAGE/S{idx}PACK.BIN"
    if not f.exists(): return None
    b = f.read_bytes()[:16]; _, s.cols, s.rows, _ = struct.unpack_from("<4I", b); s.w, s.h = s.cols * 128, s.rows * 128
    s._tables((DISC / f"PRO/WSTAG{idx}.PRO").read_bytes()); s._maps((DISC / f"DAT/FIELD/STAGE/S{idx}TMPK.BIN").read_bytes()); return s


def main():
    import multiprocessing as mp
    if not (DISC / "PRO").exists(): sys.exit("Unpack your Digimon World 3 disc first: python tools/psxdisc.py <disc folder> dw3")
    if not (OUT / "models/003.bin").exists(): sys.exit("Run tools/dw1_assets.py first")
    ids, first = stages(); known = names(first); S = {i: s for i in sorted(set(ids.values())) if (s := light(i)) and s.floor.any()}
    arrivals, links, here = {i: [] for i in S}, {i: [] for i in S}, {i: [] for i in S}
    def arrive(i, at):
        if at not in arrivals[i]: arrivals[i].append(at)
        return arrivals[i].index(at)
    if PARK in S: arrive(PARK, (930, 400))
    for i, s in S.items():
        for zone, w in enumerate(s.ways):
            to = ids.get(w["to"]) if w["kind"] in (1, 9, 10, 13, 14) else i if w["kind"] in (2, 3) else None
            if to not in S or w["x"] >= S[to].w or w["y"] >= S[to].h or len(here[i]) > 31: continue
            links[i].append((len(here[i]), zone, None)); here[i].append((FIRST + to, arrive(to, (w["x"], w["y"]))))
    if PARK in S: links[PARK].append((len(here[PARK]), 0, (930, 378, 24, 12))); here[PARK].append((TRAINING, 0))
    park = first.index(PARK)
    order = lambda i: (lambda k: k - park if k >= park and k < 0x70 else -1)(first.index(i) if i in first else first.index(i - 1))
    added, sealed = connect(S, links, arrivals, here, PARK, STATIONS + list(zip(first[park:], first[park + 1:first.index(760) + 1])))
    jobs = [(i, known.get(i, "Underground Path"), order(i), links[i], arrivals[i], here[i]) for i in S]
    if len(sys.argv) > 1: jobs = [j for j in jobs if str(j[0]) in sys.argv[1:]]
    with mp.Pool(max(1, mp.cpu_count() // 2)) as pool: done = pool.map(save, jobs, 1)
    for d in done:
        if len(sys.argv) > 1 or d[2] < 60: print(*d)
    print(f"{len(done)} World 3 stages converted, {sum(len(h) for h in here.values())} ways between them ({added} crossings added), {len([i for i in sealed if i in first])} first visits sealed: {[i for i in sealed if i in first]}")


if __name__ == "__main__": main()
