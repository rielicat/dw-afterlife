"""Converts Digimon World 1 models and maps from YOUR unpacked disc into files the game reads locally.

    python tools/psxdisc.py <disc folder> dw1
    python tools/dw1_assets.py

Output goes to work/cache, which git ignores. It is copyrighted material: never commit or share it.
This script contains no game data. Names, skeletons and tables are read from the disc's own executable.
"""
import math, struct, sys
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
DISC = ROOT / "work/dw1/disc"
OUT = ROOT / "work/cache"
EXE_BASE = 0x80090800 - 0x800          # load address minus the header (SLUS-01032)
SKELETONS, FILE_NAMES, PARA, MAPS = 0x8011CE60, 0x8011D19C, 0x8012CEB4, 0x801292D4
MOVES, MOVE_NAMES, ORIGINALS, PATHS, ITEM_COLOURS = 0x8012623C, 0x80126054, 0x8012A84C, 0x8012B66C, 0x80127BDC
PARA_SIZE, MODELS = 52, 180


class Exe:
    def __init__(self):
        self.b = (DISC / "SLUS_010.32").read_bytes()

    def at(self, addr, fmt):
        return struct.unpack_from("<" + fmt, self.b, addr - EXE_BASE)

    def text(self, addr, limit=32):
        o = addr - EXE_BASE
        return self.b[o:o + limit].split(b"\0")[0].decode("shift_jis", "replace")


def colours(raw, black_is_clear=True):
    """PlayStation 15-bit colours to RGBA. Plain zero is transparent."""
    v = np.frombuffer(raw, "<u2").astype(np.uint32)
    out = np.zeros((len(v), 4), np.uint8)
    for i, shift in enumerate((0, 5, 10)):
        c = (v >> shift) & 31
        out[:, i] = (c << 3) | (c >> 2)
    out[:, 3] = np.where((v == 0) & black_is_clear, 0, 255)
    return out


def tim(b, p=0):
    """Returns (bits per pixel, palettes [n, colours, 4], index image, vram x, vram y, clut x, clut y)."""
    magic, flags = struct.unpack_from("<II", b, p)
    assert magic == 0x10, hex(magic)
    p += 8
    mode, pal, cx, cy = flags & 7, None, 0, 0
    if flags & 8:
        size, cx, cy, w, h = struct.unpack_from("<I4H", b, p)
        per = 16 if mode == 0 else 256
        pal = colours(b[p + 12:p + 12 + w * h * 2]).reshape(-1, per, 4)
        p += size
    size, x, y, w, h = struct.unpack_from("<I4H", b, p)
    raw = np.frombuffer(b, np.uint8, w * 2 * h, p + 12)
    if mode == 0:
        img = np.stack([raw & 15, raw >> 4], 1).reshape(h, w * 4)
    elif mode == 1:
        img = raw.reshape(h, w * 2)
    else:
        raise ValueError("unsupported texture mode")
    return (4 if mode == 0 else 8), pal, img, x, y, cx, cy


def rotation(r):
    """RotMatrix: turns around Z, then Y, then X. 4096 steps make a full circle."""
    (sx, sy, sz), (cx, cy, cz) = [[f(a * math.pi / 2048) for a in r] for f in (math.sin, math.cos)]
    X = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    Y = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Z = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return X @ Y @ Z


def animation(words, start, bones):
    """Plays one animation instruction stream and records every frame as [bone][scale3, rot3, pos3]."""
    p = start
    count = words[p] & 0xFFFF; p += 1
    has_scale, count = bool(count & 0x8000), count & 0x7FFF
    pose = np.zeros((bones, 9), np.int64); pose[:, :3] = 4096
    for b in range(1, bones):
        if has_scale:
            pose[b, :3] = words[p:p + 3]; p += 3
        pose[b, 3:9] = words[p:p + 6]; p += 6
    delta, sub, reload, counter, sign = (np.zeros((bones, 9), np.int64) for _ in range(5))
    frames, frame, loop_start, loops = [], 1, p, 0
    # `loops` forever-loops would never end, so each is recorded once.
    guard = 0
    next_at = 1
    while True:
        step = delta.copy()
        counter -= np.where(sub != 0, sub, 0)
        wrap = (sub != 0) & (counter <= 0)
        counter += np.where(wrap, reload, 0)
        pose = pose + step + np.where(wrap, sign, 0)
        if (words[p] & 0xF000) == 0x1000:
            loops = words[p] & 0xFF; p += 1; loop_start = p; next_at = words[p] & 0xFFF
        ended = False
        while frame == next_at:
            op = words[p] & 0xF000
            if op == 0x0000:
                p += 1
                while words[p] & 0x8000:
                    ins = words[p] & 0xFFFF; div = words[p + 1]; p += 2
                    b = ins & 0x3F
                    for i in range(9):
                        if ins & (0x4000 >> i):
                            v = words[p]; p += 1
                            q = int(v / div) if div else 0      # C division truncates
                            rem = v - q * div
                            if b < bones:
                                delta[b, i], sub[b, i] = q, abs(rem)
                                if rem:
                                    sign[b, i] = 1 if rem > 0 else -1
                                    reload[b, i] = counter[b, i] = div
            elif op == 0x1000:
                loops = words[p] & 0xFF; p += 1; loop_start = p
            elif op == 0x2000:
                if loops != 0xFF: loops -= 1
                if loops == 0 or loops == 0xFF: p += 2; ended |= loops == 0xFF
                else: frame = words[p + 1]; p = loop_start
            elif op == 0x3000: p += 4
            elif op == 0x4000: p += 2
            else: return frames
            next_at = words[p] & 0xFFF
            guard += 1
            if guard > 5000: return frames
        frames.append(pose.copy())
        if ended or frame >= count or len(frames) >= 600: return frames
        frame += 1


def quaternion(m):
    t = np.trace(m)
    if t > 0:
        s = math.sqrt(t + 1) * 2; q = [(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, s / 4]
    else:
        i = int(np.argmax(np.diag(m))); j, k = (i + 1) % 3, (i + 2) % 3
        s = math.sqrt(max(1e-12, 1 + m[i, i] - m[j, j] - m[k, k])) * 2
        q = [0, 0, 0, (m[k, j] - m[j, k]) / s]; q[i] = s / 4; q[j] = (m[j, i] + m[i, j]) / s; q[k] = (m[k, i] + m[i, k]) / s
    return q


class Model:
    def __init__(self, exe, idx, alltim):
        self.code = exe.text(exe.at(FILE_NAMES + idx * 4, "I")[0], 5)
        para = PARA + idx * PARA_SIZE
        self.name = exe.text(para, 20)
        self.bones, self.radius, self.height, self.kind, self.level = exe.at(para + 20, "ihhBB")
        self.moves = []                                     # attack animation 46 + n belongs to the n-th technique
        for i, mv in enumerate(exe.at(para + 35, "16B")):
            if mv < 121:
                _, power, cost, _, reach, element = exe.at(MOVES + mv * 16, "ih4B")
                self.moves.append((46 + i, power, cost, reach, element, exe.text(exe.at(MOVE_NAMES + mv * 4, "I")[0], 32)))
        same = exe.at(ORIGINALS + idx * 2, "h")[0]; same = same if same > 0 else idx
        self.grows = [t for t in exe.at(PATHS + (same - 1) * 11 + 5, "6b") if t > 0] if 1 <= same <= 62 else []
        skel = exe.at(SKELETONS + idx * 4, "I")[0]
        self.skeleton = [exe.at(skel + i * 2, "bb") for i in range(self.bones)]
        path = next((p for p in (DISC / f"CHDAT/MMD{idx // 30}").iterdir() if p.stem.upper() == self.code.upper()), None)
        if path is None: raise FileNotFoundError(self.code)
        mmd = path.read_bytes()
        tmd, anim = struct.unpack_from("<2I", mmd)
        _, self.pal, self.img, *_ = tim(alltim[idx * 0x4800:(idx + 1) * 0x4800])
        self.meshes = [self._mesh(mmd, tmd, o) for o in range(struct.unpack_from("<I", mmd, tmd + 8)[0])]
        words = np.frombuffer(mmd[anim:len(mmd) & ~1], "<i2").astype(int).tolist() + [0] * 64
        first = struct.unpack_from("<I", mmd, anim)[0]
        table = struct.unpack_from(f"<{first // 4}I", mmd, anim)
        self.anims = {}
        for i, off in enumerate(table):
            if off and off % 2 == 0 and off < len(mmd) - anim:
                try: frames = animation(words, off // 2, self.bones)
                except IndexError: frames = []
                if frames: self.anims[i] = frames

    def _mesh(self, b, tmd, o):
        """A list of triangles: each corner is (x y z, nx ny nz, u v, palette, r g b)."""
        base = tmd + 12
        vo, nv, no, nn, po, np_, _ = struct.unpack_from("<6Ii", b, base + o * 28)
        V = np.frombuffer(b, "<i2", nv * 4, base + vo).reshape(-1, 4)[:, :3]
        N = np.frombuffer(b, "<i2", nn * 4, base + no).reshape(-1, 4)[:, :3] / 4096
        out, p = [], base + po
        for _ in range(np_):
            olen, ilen, flag, mode = b[p:p + 4]; d = p + 4; p = d + ilen * 4
            if mode >> 5 != 1: continue
            quad, tex, smooth = bool(mode & 8), bool(mode & 4), bool(mode & 16)
            n = 4 if quad else 3
            uv, pal, col, page = [(0, 0)] * n, -1, (255, 255, 255), 0
            if tex:
                uv = [tuple(b[d + i * 4:d + i * 4 + 2]) for i in range(n)]
                cba = struct.unpack_from("<H", b, d + 2)[0]; pal = (cba >> 6) & 7
                d += n * 4
            else:
                col = tuple(b[d:d + 3]); d += 4 * (n if flag & 4 else 1)
            idx = struct.unpack_from(f"<{n * 2}H", b, d)
            if smooth: ni, vi = idx[0:n * 2:2], idx[1:n * 2:2]
            else: ni, vi = (idx[0],) * n, idx[1:n + 1]
            if max(vi) >= nv or max(ni) >= max(1, nn): continue
            c = [(*V[vi[i]], *N[ni[i]], *uv[i], pal, *col) for i in range(n)]
            out.append((c[0], c[1], c[2]))
            if quad: out.append((c[2], c[1], c[3]))
        return out

    def atlas(self):
        """All palettes side by side vertically would waste space, so only the used ones are stacked."""
        used = sorted({c[8] for m in self.meshes for t in m for c in t if c[8] >= 0})
        rows = [self.pal[min(i, len(self.pal) - 1)][self.img] for i in used] or [np.full((4, 4, 4), 255, np.uint8)]
        return np.concatenate(rows), {u: i for i, u in enumerate(used)}

    def world(self, frame):
        """Bone matrices in model space for one frame."""
        M = []
        for b, (mesh, parent) in enumerate(self.skeleton):
            f = frame[b]
            m = np.eye(4); m[:3, :3] = rotation(f[3:6]) * (np.array(f[:3]) / 4096); m[:3, 3] = f[6:9]
            M.append(M[parent] @ m if 0 <= parent < b else m)
        return M


def preview(model, anim=0, frame=0, size=220, turn=.6, hands=()):
    """A small software render, used only to check the conversion by eye."""
    tex, slot = model.atlas(); th = model.img.shape[0]
    M = model.world(model.anims[anim][min(frame, len(model.anims[anim]) - 1)])
    img, z = np.full((size, size, 3), (34, 40, 74), np.uint8), np.full((size, size), 1e9)
    R = np.array([[math.cos(turn), 0, math.sin(turn)], [0, 1, 0], [-math.sin(turn), 0, math.cos(turn)]])
    pts = np.array([(M[b] @ (*c[:3], 1))[:3] for b, (m, _) in enumerate(model.skeleton) if m >= 0 for t in model.meshes[m] for c in t]) @ R.T
    lo, hi = pts.min(0), pts.max(0); s = size * .9 / max(hi[0] - lo[0], hi[1] - lo[1], 1); mid = (lo + hi) / 2
    for b, (m, _) in enumerate(model.skeleton):
        if m < 0: continue
        for t in model.meshes[m]:
            P = np.array([R @ (M[b] @ (*c[:3], 1))[:3] for c in t]); P[:, :2] = (P[:, :2] - mid[:2]) * s + size / 2
            x0, y0 = np.maximum(np.floor(P[:, :2].min(0)).astype(int), 0); x1, y1 = np.minimum(np.ceil(P[:, :2].max(0)).astype(int) + 1, size)
            (ax, ay, az), (bx, by, bz), (cx, cy, cz) = P; area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
            if abs(area) < 1e-6 or x1 <= x0 or y1 <= y0: continue
            Y, X = np.mgrid[y0:y1, x0:x1] + .5
            w1 = ((X - ax) * (cy - ay) - (cx - ax) * (Y - ay)) / area; w2 = ((bx - ax) * (Y - ay) - (X - ax) * (by - ay)) / area; w0 = 1 - w1 - w2
            d = w0 * az + w1 * bz + w2 * cz; ok = (w0 >= -.001) & (w1 >= -.001) & (w2 >= -.001) & (d < z[y0:y1, x0:x1])
            if t[0][8] >= 0:
                u = np.clip(w0 * t[0][6] + w1 * t[1][6] + w2 * t[2][6], 0, tex.shape[1] - 1).astype(int)
                v = np.clip(w0 * t[0][7] + w1 * t[1][7] + w2 * t[2][7], 0, th - 1).astype(int) + slot[t[0][8]] * th
                col = tex[v, u]; ok &= col[..., 3] > 0; col = col[..., :3]
            else: col = np.broadcast_to(np.array(t[0][9:12], np.uint8), (*X.shape, 3))
            img[y0:y1, x0:x1][ok] = col[ok]; z[y0:y1, x0:x1][ok] = d[ok]
    return img


class Map:
    """A prerendered backdrop, its camera, its foreground pieces and its walkable squares."""

    def __init__(self, exe, idx, hour=0):
        o = MAPS + idx * 16
        self.index, self.code = idx, exe.text(o, 10)
        n8, n4, self.flags, self.doors, _, _ = exe.at(o + 10, "6b")
        path = next((p for p in (DISC / "MAP").rglob("*") if p.name.upper() == self.code.upper() + ".MAP"), None)
        if path is None: raise FileNotFoundError(self.code)
        m = path.read_bytes()
        t = next(p for p in path.parent.iterdir() if p.name.upper() == self.code.upper() + ".TFS").read_bytes()
        heads = iter(struct.unpack_from("<64I", m))
        s = struct.unpack_from("<40i", m, so := next(heads))
        self.eye, self.target = [v * 2 for v in s[0:3]], [v * 2 for v in s[3:6]]
        self.lights = [s[6 + i * 6:12 + i * 6] for i in range(3)]
        self.ambient, self.projection, self.w, self.h = s[24:27], s[27], s[36], s[37]
        tiles = struct.unpack_from(f"<{self.w * self.h}i", m, so + 38 * 4)
        vram = np.zeros((512, 1024), "<u2")
        n = struct.unpack_from("<I", t, 4)[0]; p = 8
        self.palettes = [colours(t[p + i * 512:p + i * 512 + 512], False) for i in range(n)]
        raw_pal = np.frombuffer(t, "<u2", 256 * n, p).reshape(n, 256); vram[480, :256] = raw_pal[min(hour, n - 1)]; p += n * 512
        self.image = np.zeros((self.h * 128, self.w * 128, 3), np.uint8)
        for i, tile in enumerate(tiles):
            if tile == -1: continue
            p += 4
            px = np.frombuffer(t, np.uint8, 16384, p).reshape(128, 128); p += 16384
            y, x = i // self.w * 128, i % self.w * 128
            self.image[y:y + 128, x:x + 128] = self.palettes[min(hour, n - 1)][px][..., :3]
        self.pieces = []
        if n8 or n4:
            for k in range(n8 + n4):
                self._upload(vram, m, next(heads), k >= n8, k == n8)
            self._pieces(vram, m, next(heads))
        e = next(heads)                                     # ten entrances and exits, then the creatures placed here
        w = np.frombuffer(m, "<i2", 60, e).reshape(6, 10)
        self.creatures = self._creatures(m, e + 120) if self.flags & 0x80 else []
        self.entrances = [dict(x=int(w[0, i]), y=int(w[1, i]), z=int(w[2, i]), turn=int(w[3, i]), map=int(w[4, i]), entrance=int(w[5, i])) for i in range(10)]
        c = next(heads)
        self.ground = np.frombuffer(m, np.uint8, 10000, c).reshape(100, 100)

    @staticmethod
    def _upload(vram, b, p, four, first):
        flags = struct.unpack_from("<I", b, p + 4)[0]; p += 8
        if flags & 8:
            size, x, y, w, h = struct.unpack_from("<I4H", b, p); pal = np.frombuffer(b, "<u2", w * h, p + 12)
            if not four and y != 480: vram[y:y + h, x:x + w] = pal.reshape(h, w)[:512 - y]
            if four and first:
                for i in range(h): vram[486, i * 16:i * 16 + 16] = pal[i * 16:i * 16 + 16]
            p += size
        size, x, y, w, h = struct.unpack_from("<I4H", b, p)
        vram[y:y + h, x:x + w] = np.frombuffer(b, "<u2", w * h, p + 12).reshape(h, w)

    @staticmethod
    def _creatures(b, p):
        out = []; n = struct.unpack_from("<h", b, p)[0]; p += 2
        for _ in range(n):
            out.append((struct.unpack_from("<h", b, p)[0], struct.unpack_from("<h", b, p + 22)[0])); p += 66
            p += 18 + struct.unpack_from("<h", b, p)[0] * 6
        return out

    def _pieces(self, vram, b, p):
        n = struct.unpack_from("<h", b, p)[0]; p += 2
        kinds = [struct.unpack_from("<9h", b, p + i * 18) for i in range(n)]; p += n * 18
        n = struct.unpack_from("<h", b, p)[0]; p += 2
        for i in range(n):
            v = struct.unpack_from("<19h", b, p + i * 38)
            first = next((k for k in v[:8] if k >= 0), None)
            if first is None or first >= len(kinds) or v[18] == 1 or v[18] & 0x80: continue
            frames = [k for k in v[:8] if 0 <= k < len(kinds) and 0 < kinds[k][2] <= 512 and 0 < kinds[k][3] <= 512]
            if not frames: continue
            self.pieces.append(dict(x=v[16], y=v[17], at=kinds[first][4:7], blend=kinds[first][8],
                                    frames=[self._piece(vram, kinds[k]) for k in frames], times=v[8:8 + len(frames)]))

    @staticmethod
    def _piece(vram, k):
        tx, ty, w, h, _, _, _, clut, _ = k
        u, v = np.arange(w) + tx % 256, np.minimum(np.arange(h) + ty % 256, 511)
        if clut == -1 or clut >= 16:
            word = vram[v][:, np.minimum(384 + (tx // 256) * 128 + u // 2, 1023)]; px = (word >> (8 * (u % 2))) & 255
            pal = vram[480 if clut == -1 else min(clut + 468, 511), :256]
        else:
            word = vram[v][:, np.minimum(384 + (tx // 256) * 64 + u // 4, 1023)]; px = (word >> (4 * (u % 4))) & 15
            pal = vram[486, clut * 16:clut * 16 + 16]
        out = np.array(colours(pal[px].astype("<u2").tobytes())).reshape(h, w, 4)
        if k[8] != 4: out[..., 3][(out[..., 3] > 0) & (pal[px] >= 0x8000)] = 128        # only these see-through
        return out

    def camera(self):
        """Rows: right, down, forward (GsSetRefView2 with no roll)."""
        e, t = np.array(self.eye, float), np.array(self.target, float)
        f = (t - e) / np.linalg.norm(t - e); r = np.cross([0, 1, 0], f); r /= np.linalg.norm(r)
        return np.array([r, np.cross(f, r), f]), e

    def project(self, p):
        """World point to a pixel of the whole backdrop. The target point sits in the middle of the picture."""
        R, e = self.camera(); c = R @ (np.array(p, float) - e)
        return self.w * 64 + c[0] * self.projection / c[2], self.h * 64 + c[1] * self.projection / c[2], c[2]


# ---- writing the local cache ----

HD = 3


def enlarge(rgb, k=HD, crisp=80):
    """Smooths away the 256-colour dither, enlarges, then restores the edges."""
    from PIL import Image, ImageFilter
    a = rgb.astype(np.float32); pad = np.pad(a, ((1, 1), (1, 1), (0, 0)), "edge")
    total, weight = a * 1.0, np.ones(a.shape[:2], np.float32)
    for dy in (-1, 0, 1):                       # an edge-preserving average of close colours
        for dx in (-1, 0, 1):
            if dx or dy:
                n = pad[1 + dy:1 + dy + a.shape[0], 1 + dx:1 + dx + a.shape[1]]
                w = np.exp(-((n - a) ** 2).sum(2) / 900) * (.8 if dx and dy else 1)
                total += n * w[..., None]; weight += w
    im = Image.fromarray(np.clip(total / weight[..., None], 0, 255).astype(np.uint8))
    return im.resize((im.width * k, im.height * k), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2.2, crisp, 1))


def enlarge_alpha(a, k=HD):
    from PIL import Image
    im = Image.fromarray((a > 0).astype(np.uint8) * 255)
    v = np.asarray(im.resize((im.width * k, im.height * k), Image.BICUBIC), np.float32) / 255
    return (np.clip((v - .5) * 1.8 + .5, 0, 1) * 255).astype(np.uint8)


def bleed(rgba, times=6):
    """Spreads colour into transparent texels, so smooth filtering leaves no dark outlines."""
    rgb, ok = rgba[..., :3].astype(np.float32), rgba[..., 3] > 0
    for _ in range(times):
        p, q = np.pad(rgb * ok[..., None], ((1, 1), (1, 1), (0, 0))), np.pad(ok.astype(np.float32), 1)
        s = sum(p[1 + y:p.shape[0] - 1 + y, 1 + x:p.shape[1] - 1 + x] for y in (-1, 0, 1) for x in (-1, 0, 1))
        n = sum(q[1 + y:q.shape[0] - 1 + y, 1 + x:q.shape[1] - 1 + x] for y in (-1, 0, 1) for x in (-1, 0, 1))
        new = ~ok & (n > 0); rgb[new] = (s / np.maximum(n, 1)[..., None])[new]; ok |= new
    return rgb.astype(np.uint8)


def save_model(exe, idx, alltim):
    from PIL import Image
    m = Model(exe, idx, alltim)
    tex, slot = m.atlas(); th = m.img.shape[0]
    rgb = np.concatenate([np.asarray(enlarge(bleed(tex[y:y + th]))) for y in range(0, tex.shape[0], th)])
    a = np.concatenate([enlarge_alpha(tex[y:y + th, :, 3]) for y in range(0, tex.shape[0], th)])
    Image.fromarray(np.dstack([rgb, a])).save(OUT / f"models/{idx:03}.png", compress_level=3)
    name = m.name.encode("utf8")[:31]
    out = [struct.pack("<4s32s6i", b"DWM1", name, m.kind, m.level, m.radius, m.height, m.bones, len(m.anims))]
    out.append(struct.pack("<2i", len(m.moves), len(m.grows)) + struct.pack(f"<{len(m.grows)}i", *m.grows))
    for a, power, cost, reach, element, title in m.moves: out.append(struct.pack("<5i32s", a, power, cost, reach, element, title.encode("utf8")[:31]))
    for mesh, parent in m.skeleton:
        tris = m.meshes[mesh] if 0 <= mesh < len(m.meshes) else []
        out.append(struct.pack("<2i", parent, len(tris)))
        v = [(*c[:6], (c[6] + .5) / tex.shape[1] if c[8] >= 0 else -1, (c[7] + .5 + slot.get(c[8], 0) * th) / tex.shape[0], *(x / 255 for x in c[9:12])) for t in tris for c in t]
        out.append(np.array(v, "<f4").tobytes())
    for k, frames in m.anims.items():
        out.append(struct.pack("<2i", k, len(frames)))
        rows = []
        for f in frames:
            for b in range(m.bones):
                q = quaternion(rotation(f[b][3:6]))
                rows.append((*f[b][6:9], *(round(x * 16384) for x in q), *f[b][:3]))
        out.append(np.clip(np.array(rows), -32768, 32767).astype("<i2").tobytes())
    (OUT / f"models/{idx:03}.bin").write_bytes(b"".join(out))
    return f"{idx:03} {m.name}"


def layered(rgb, solid, glass, blend):
    """Colour already multiplied by coverage, so one blend mode shows solid, half, added and darkened texels alike."""
    decode = lambda v: np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)
    v = rgb.astype(np.float32) / 255; light = decode(v); so, gl = solid[..., None] / 255., glass[..., None] / 255.
    col, cover = light * so, so * 1.
    if blend == 0: col, cover = col + light * gl / 2, cover + gl / 2
    elif blend == 1: col = col + light * gl
    elif blend == 2: cover = cover + gl * v.mean(2, keepdims=True)
    elif blend == 3: col = col + decode(v / 4) * gl
    col = np.clip(col, 0, 1); col = np.where(col <= .0031308, col * 12.92, 1.055 * col ** (1 / 2.4) - .055)
    return np.round(np.dstack([col, np.clip(cover, 0, 1)]) * 255).astype(np.uint8)


def save_map(exe, idx):
    from PIL import Image
    first = Map(exe, idx); hours = min(3, len(first.palettes)) if not first.flags & 0x40 else 1
    boxes, W, H, tints = None, 2048, 0, []
    for hour in range(hours):
        m = first if hour == 0 else Map(exe, idx, hour)
        enlarge(m.image).save(OUT / f"maps/{idx:03}_{hour}.jpg", quality=93)
        if not hour: ambience(m.image, idx)
        Image.fromarray(m.image.astype(np.uint8)).save(OUT / f"maps/{idx:03}_{hour}src.png")
        tints.append(m.image.reshape(-1, 3).mean(0) / np.maximum(first.image.reshape(-1, 3).mean(0), 1))
        sprites = []
        for p in m.pieces:
            for f in p["frames"]:
                h, w = f.shape[:2]; G = 3
                y0, x0 = p["y"] - G, p["x"] - G         # upscaled together with what is behind it, so no outline shows
                ys, xs = np.clip(np.arange(h + 2 * G) + y0, 0, m.image.shape[0] - 1), np.clip(np.arange(w + 2 * G) + x0, 0, m.image.shape[1] - 1)
                back = m.image[ys][:, xs].copy(); solid = f[..., 3] > 0
                if not (f[..., 3] == 255).any(): back[:] = 0
                back[G:G + h, G:G + w][solid] = f[..., :3][solid]
                rgb = np.asarray(enlarge(back))[G * HD:(G + h) * HD, G * HD:(G + w) * HD]
                mask = lambda on: enlarge_alpha(np.pad(on, G))[G * HD:(G + h) * HD, G * HD:(G + w) * HD]
                sprites.append(layered(rgb, mask(f[..., 3] == 255), mask(f[..., 3] == 128), p["blend"]))
        if boxes is None:
            boxes, x, y, row = [None] * len(sprites), 0, 0, 0
            for i in sorted(range(len(sprites)), key=lambda i: -sprites[i].shape[0]):
                h, w = sprites[i].shape[:2]
                if x + w > W: x, y, row = 0, y + row + 4, 0
                boxes[i] = (x, y, w, h); x += w + 4; row = max(row, h)
            H = max(4, y + row)
        if sprites:
            sheet = np.zeros((H, W, 4), np.uint8)
            for s, (x, y, w, h) in zip(sprites, boxes):      # edges repeated once, so neighbouring pieces join without a seam
                ys, xs = np.arange(max(0, y - 1), min(H, y + h + 1)), np.arange(max(0, x - 1), min(W, x + w + 1))
                sheet[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1] = s[np.clip(ys - y, 0, h - 1)][:, np.clip(xs - x, 0, w - 1)]
            Image.fromarray(sheet).save(OUT / f"maps/{idx:03}_{hour}p.png", compress_level=3)
    m = first
    out = [struct.pack("<4s32s", b"DWP1", m.code.encode()), struct.pack("<5i", m.w * 128, m.h * 128, hours, len(m.pieces), len(m.creatures)),
           struct.pack("<7f", *m.eye, *m.target, m.projection), np.array((tints * 3)[:3], "<f4").tobytes()]
    for e in m.entrances: out.append(struct.pack("<6i", e["x"], e["y"], e["z"], e["turn"], e["map"], e["entrance"]))
    out += [m.ground.tobytes(), struct.pack(f"<{len(m.creatures) * 2}i", *(v for c in m.creatures for v in c))]
    i = 0
    for p in m.pieces:
        h, w = p["frames"][0].shape[:2]
        out.append(struct.pack("<4i3f2i", p["x"], p["y"], w, h, *p["at"], p["blend"], len(p["frames"])))
        for t in p["times"]:
            x, y, bw, bh = boxes[i]; i += 1
            out.append(struct.pack("<i4f", t, x / W, y / H, (x + bw) / W, (y + bh) / H))
    (OUT / f"maps/{idx:03}.bin").write_bytes(b"".join(out))
    return f"{idx:03} {m.code}"


def save_items(exe):
    """Item icons, 16 to a row."""
    from PIL import Image
    _, pal, img, *_ = tim((DISC / "ETCDAT/ITEM.TIM").read_bytes())
    sheet = np.zeros((128 * 4, 256 * 4, 4), np.uint8)
    for i, c in enumerate(exe.at(ITEM_COLOURS, "128B")):
        y, x = i // 16 * 16, i % 16 * 16
        icon = pal[min(c, len(pal) - 1)][img[y:y + 16, x:x + 16]]
        sheet[y * 4:y * 4 + 64, x * 4:x * 4 + 64] = np.dstack([np.asarray(enlarge(bleed(icon, 3), 4)), enlarge_alpha(icon[..., 3], 4)])
    Image.fromarray(sheet).save(OUT / "items.png")


def ambience(rgb, number):
    """A tiny blurred copy of the picture: how light and which colour each spot is, so characters can match it."""
    from PIL import Image
    im = Image.fromarray(np.asarray(rgb)[..., :3].astype(np.uint8)); im.resize((max(1, im.width // 16), max(1, im.height // 16)), Image.BOX).resize((max(1, im.width // 32), max(1, im.height // 32)), Image.BOX).save(OUT / f"maps/{number:03}_a.png")


ITEMS = 2000                                # item pictures as small solid objects: model 2000 + item number


def save_objects(ids):
    """Puffs item pictures up into rounded solids, so that they lie on the ground, take light and drop shadows."""
    from PIL import Image
    sheet = np.asarray(Image.open(OUT / "items.png").convert("RGBA")); n = 24
    for i in ids:
        pic = sheet[i // 16 * 64:i // 16 * 64 + 64, i % 16 * 64:i % 16 * 64 + 64]; solid = pic[..., 3] > 110
        far = np.zeros(solid.shape); left = np.pad(solid, 1)               # how deep inside the outline each pixel lies
        while left.any():
            far += left[1:-1, 1:-1]; q = left.copy(); q[1:] &= left[:-1]; q[:-1] &= left[1:]; q[:, 1:] &= left[:, :-1]; q[:, :-1] &= left[:, 1:]; left = q
        rows, cols = np.nonzero(solid); c = np.linspace(0, 63, n + 1); Y, X = np.meshgrid(c, c, indexing="ij"); near = lambda m: m[np.round(Y).astype(int), np.round(X).astype(int)]
        for _ in range(3): far = sum(np.pad(far, 1, "edge")[1 + y:65 + y, 1 + x:65 + x] for y in (-1, 0, 1) for x in (-1, 0, 1)) / 9
        deep = np.sqrt(np.clip(near(far) / max(1, far.max()), 0, 1)) * 15; on = near(solid); k = 78 / max(np.ptp(rows), np.ptp(cols), 1); mx, low = (cols.min() + cols.max()) / 2, rows.max()
        lean = math.radians(38); out = []
        def corner(r, q, side):
            g = lambda a, b: deep[np.clip(a, 0, n), np.clip(b, 0, n)]; z = side * deep[r, q] * k; N = np.array([-(g(r, q + 1) - g(r, q - 1)) * n / 126, -(g(r + 1, q) - g(r - 1, q)) * n / 126, 1.]) * (1, 1, side); N /= np.linalg.norm(N)
            x, y = (X[r, q] - mx) * k, (Y[r, q] - low) * k; turn = lambda p: (p[0], p[1] * math.cos(lean) - p[2] * math.sin(lean), p[1] * math.sin(lean) * -1 - p[2] * math.cos(lean))
            x, y, z = turn((x, y, z)); return (x, y - 5, z, *turn(N), (X[r, q] + .5) / 64, (Y[r, q] + .5) / 64, 1, 1, 1)
        for r in range(n):
            for q in range(n):
                quad = [(r, q), (r, q + 1), (r + 1, q + 1), (r + 1, q)]
                if sum(on[p] for p in quad) < 2: continue
                for side in (1, -1): P = [corner(*p, side) for p in quad]; out += [P[0], P[1], P[2], P[0], P[2], P[3]]
        Image.fromarray(pic).save(OUT / f"models/{ITEMS + i}.png"); still = np.array([[0, 0, 0, 0, 0, 0, 16384, 4096, 4096, 4096]], "<i2")
        (OUT / f"models/{ITEMS + i}.bin").write_bytes(b"".join([struct.pack("<4s32s6i", b"DWM1", b"item", 3, 0, 40, 60, 1, 1), struct.pack("<2i", 0, 0), struct.pack("<2i", -1, len(out) // 3), np.array(out, "<f4").tobytes(), struct.pack("<2i", 0, 1), still.tobytes()]))


def save_tamer():
    """Marks which parts of the tamer's picture are clothes, hair and skin, so players can recolour them."""
    from PIL import Image
    a = np.asarray(Image.open(OUT / "models/000.png").convert("RGB")).astype(float); part = np.zeros(a.shape[:2], np.uint8); h = a.shape[0] // 8
    hi, lo = a.max(2), a.min(2); sat = (hi - lo) / np.maximum(hi, 1); red, green, blue = a[..., 0], a[..., 1], a[..., 2]
    def mark(slots, where, n):
        for k in slots: part[k * h:k * h + h][where[k * h:k * h + h]] = n
    tan = (red > 130) & (red >= green) & (green > blue) & (sat < .62); gold = (red > 90) & (green > red * .5) & (green > blue * 1.45) & (sat > .5); rusty = (red > 70) & (green < red * .68) & (sat > .35)
    mark([1], (sat < .25) & (hi < 190), 1); mark([2, 4], gold, 2); mark([2, 3], rusty, 3); mark([5], hi < 150, 4); mark([7], rusty & (hi > 90), 5)
    mark([0, 6], tan, 7); dark = (hi < 150) & (sat < .8); w = a.shape[1]; hair = np.zeros_like(dark)
    hair[6 * h:6 * h + int(h * .3), int(w * .105):int(w * .22)] = True; hair[6 * h:6 * h + int(h * .07), :int(w * .22)] = True; hair[6 * h + int(h * .4):7 * h, int(w * .6):] = True
    mark([6], dark & hair & (hi > 18), 6); Image.fromarray(part * 30).save(OUT / "models/tamer.png")


def _work(job):
    kind, idx = job; exe = Exe()
    try:
        return save_model(exe, idx, (DISC / "CHDAT/ALLTIM.TIM").read_bytes()) if kind == "model" else save_map(exe, idx)
    except FileNotFoundError: return None          # a few table entries have no file on the disc


def main():
    import multiprocessing as mp
    if not (DISC / "SLUS_010.32").exists(): sys.exit("Unpack your Digimon World disc first: python tools/psxdisc.py <disc folder> dw1")
    for d in ("models", "maps"): (OUT / d).mkdir(parents=True, exist_ok=True)
    save_items(Exe())
    jobs = [("map", i) for i in range(239)] + [("model", i) for i in range(MODELS)]
    if len(sys.argv) > 1: jobs = [(a.split(":")[0], int(a.split(":")[1])) for a in sys.argv[1:]]
    with mp.Pool(max(1, mp.cpu_count() - 2)) as pool:
        done = [r for r in pool.imap_unordered(_work, jobs) if r]
        pool.map(save_objects, [[i] for i in range(128)]); save_tamer()
    print(f"{len(done)} of {len(jobs)} converted into {OUT.relative_to(ROOT)}")


if __name__ == "__main__": main()
