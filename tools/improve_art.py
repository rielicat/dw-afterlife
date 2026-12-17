"""Optional: repaints the converted pictures in more detail with local AI models, through a running ComfyUI.

Every picture stays on this computer. Models used, all Apache-2.0 and downloaded from Hugging Face:
  SeedVR2 7B (fp8)  Comfy-Org/SeedVR2: diffusion_models/seedvr2_7b_fp8_e4m3fn.safetensors, vae/seedvr2_ema_vae_fp16.safetensors
  FLUX.2 klein 4B   black-forest-labs/FLUX.2-klein-4b-fp8 and Comfy-Org/flux2-klein-4B (qwen_3_4b text encoder, flux2-vae)
Start ComfyUI with those files where it finds them, then:
  python tools/improve_art.py maps [stage numbers]     World 3 stages and World 1 maps
  python tools/improve_art.py test <picture> <out>     one picture, to compare
Add --repaint to let FLUX add painterly texture after SeedVR2 (four times slower).
A picture is restored in overlapping tiles: SeedVR2 rebuilds detail at three times the size, and FLUX can then add painterly
texture, lightly enough that every outline, door and colour stays where it was. The edges of tiles are blended away.
"""
import io, json, sys, time, uuid, urllib.request
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent; CACHE = ROOT / "work/cache"; URL = "http://127.0.0.1:8188"
TILE, OVERLAP, SCALE = 448, 64, 3
PROMPT = ("Sharp detailed hand-painted isometric game background, crisp clean painted texture on grass, stone, wood, "
          "metal and water, soft natural shading, same composition, same colours")


def call(path, data=None, kind="application/json"):
    for wait in (2, 5, 15, 30, 60, 0):          # a busy server can stop answering for a while
        try:
            req = urllib.request.Request(URL + path, data=data, headers={"Content-Type": kind} if data else {})
            with urllib.request.urlopen(req, timeout=600) as r: return r.read()
        except OSError:
            if not wait: raise
            time.sleep(wait)


def upload(im):
    name, edge = f"dw_{uuid.uuid4().hex}.png", uuid.uuid4().hex; buf = io.BytesIO(); im.save(buf, "PNG")
    body = (f"--{edge}\r\nContent-Disposition: form-data; name=\"image\"; filename=\"{name}\"\r\nContent-Type: image/png\r\n\r\n").encode() + buf.getvalue() + \
           f"\r\n--{edge}\r\nContent-Disposition: form-data; name=\"overwrite\"\r\n\r\ntrue\r\n--{edge}--\r\n".encode()
    return json.loads(call("/upload/image", body, f"multipart/form-data; boundary={edge}"))["name"]


def run(graph):
    """Queues a graph and returns the first picture it saves."""
    pid = json.loads(call("/prompt", json.dumps({"prompt": graph, "client_id": "dw"}).encode()))["prompt_id"]
    while True:
        h = json.loads(call(f"/history/{pid}"))
        if pid in h:
            if h[pid]["status"].get("status_str") == "error": raise RuntimeError(json.dumps(h[pid]["status"])[:2000])
            for out in h[pid]["outputs"].values():
                for f in out.get("images", []):
                    return Image.open(io.BytesIO(call(f"/view?filename={f['filename']}&subfolder={f['subfolder']}&type={f['type']}"))).convert("RGB")
        time.sleep(.3)


def restore(im):
    """SeedVR2: one step, which rebuilds plausible detail. `im` is already at the size wanted."""
    n = lambda kind, **i: {"class_type": kind, "inputs": i}
    return run({
        "1": n("LoadImage", image=upload(im)), "2": n("UNETLoader", unet_name="seedvr2_7b_fp8_e4m3fn.safetensors", weight_dtype="default"),
        "3": n("VAELoader", vae_name="seedvr2_ema_vae_fp16.safetensors"), "4": n("SeedVR2Preprocess", resized_images=["1", 0]),
        "5": n("VAEEncodeTiled", pixels=["4", 0], vae=["3", 0], tile_size=768, overlap=128, temporal_size=64, temporal_overlap=8),
        "6": n("SeedVR2Conditioning", model=["2", 0], vae_conditioning=["5", 0]),
        "7": n("KSampler", model=["2", 0], seed=7, steps=1, cfg=1, sampler_name="euler", scheduler="simple", positive=["6", 0], negative=["6", 1], latent_image=["5", 0], denoise=1),
        "8": n("VAEDecodeTiled", samples=["7", 0], vae=["3", 0], tile_size=768, overlap=128, temporal_size=64, temporal_overlap=8),
        "9": n("SeedVR2PostProcessing", images=["8", 0], original_resized_images=["1", 0], color_correction_method="lab"), "10": n("SaveImage", images=["9", 0], filename_prefix="dw")})


def repaint(im, strength=.3, prompt=PROMPT):
    """FLUX.2 klein, starting from the picture itself, so it only refines what is there."""
    n = lambda kind, **i: {"class_type": kind, "inputs": i}
    return run({
        "1": n("LoadImage", image=upload(im)), "2": n("UNETLoader", unet_name="flux-2-klein-4b-fp8.safetensors", weight_dtype="default"),
        "3": n("CLIPLoader", clip_name="qwen_3_4b.safetensors", type="flux2"), "4": n("VAELoader", vae_name="flux2-vae.safetensors"),
        "5": n("CLIPTextEncode", clip=["3", 0], text=prompt), "6": n("VAEEncode", pixels=["1", 0], vae=["4", 0]),
        "7": n("ReferenceLatent", conditioning=["5", 0], latent=["6", 0]), "8": n("CLIPTextEncode", clip=["3", 0], text=""),
        "9": n("CFGGuider", model=["2", 0], positive=["7", 0], negative=["8", 0], cfg=1),
        "10": n("BasicScheduler", model=["2", 0], scheduler="simple", steps=max(4, round(4 / strength)), denoise=strength),
        "11": n("KSamplerSelect", sampler_name="euler"), "12": n("RandomNoise", noise_seed=11),
        "13": n("SamplerCustomAdvanced", noise=["12", 0], guider=["9", 0], sampler=["11", 0], sigmas=["10", 0], latent_image=["6", 0]),
        "14": n("VAEDecode", samples=["13", 0], vae=["4", 0]), "15": n("SaveImage", images=["14", 0], filename_prefix="dw")})


def tiled(im, scale=SCALE, strength=.3):
    """The whole picture, tile by tile, blended where tiles overlap."""
    W, H = im.size; out = np.zeros((H * scale, W * scale, 3), np.float32); weight = np.zeros((H * scale, W * scale, 1), np.float32)
    step = TILE - OVERLAP; xs = list(range(0, max(1, W - OVERLAP), step)); ys = list(range(0, max(1, H - OVERLAP), step))
    for y in ys:
        for x in xs:
            x0, y0 = min(x, max(0, W - TILE)), min(y, max(0, H - TILE)); box = (x0, y0, min(W, x0 + TILE), min(H, y0 + TILE))
            part = im.crop(box); big = part.resize((part.width * scale, part.height * scale), Image.LANCZOS)
            done = restore(big)
            if strength > 0: done = repaint(done, strength).resize(done.size, Image.LANCZOS)
            a = np.asarray(done.resize(big.size, Image.LANCZOS), np.float32); h, w = a.shape[:2]; f = OVERLAP * scale
            ramp = lambda n, lo, hi: np.minimum(np.clip((np.arange(n) + .5) / f, 0, 1) if lo else 1, np.clip((n - np.arange(n) - .5) / f, 0, 1) if hi else 1)
            m = (ramp(h, box[1] > 0, box[3] < H)[:, None] * ramp(w, box[0] > 0, box[2] < W)[None, :])[..., None] + 1e-4
            out[box[1] * scale:box[1] * scale + h, box[0] * scale:box[0] * scale + w] += a * m; weight[box[1] * scale:box[1] * scale + h, box[0] * scale:box[0] * scale + w] += m
            print(f"  tile {box}", flush=True)
    return Image.fromarray(np.clip(out / weight, 0, 255).astype(np.uint8))


def maps(only):
    """Stages along the story first, then the rest of World 3, then World 1. Pictures already done are skipped."""
    sys.path.insert(0, str(ROOT / "tools")); from dw1_assets import layered
    first = [3330, 3335, 3200, 3205, 3340, 3345, 3350, 3210, 3215, 3220, 112]
    every = sorted({int(p.name[:p.name.index("_")]) for p in (CACHE / "maps").glob("*src.png")})
    for n in [int(x) for x in only] or first + [n for n in every if n not in first]:
        for src in sorted((CACHE / "maps").glob(f"{n:03}_*src.png")):
            if src.name.endswith("_fsrc.png"): continue
            hour = src.name[len(f"{n:03}_"):-len("src.png")] or "0"; out = CACHE / f"maps/{n:03}_{hour}hd.jpg"
            if out.exists() and out.stat().st_mtime > src.stat().st_mtime: continue
            print(f"{src.name}", flush=True); t = time.time(); fine = tiled(Image.open(src).convert("RGB"), strength=STRENGTH); fine.save(out, quality=92)
            front, old = CACHE / f"maps/{n:03}_fsrc.png", CACHE / f"maps/{n:03}_f.png"
            if hour == "0" and front.exists() and old.exists():      # the layer in front, cut out exactly as before
                whole = tiled(Image.open(front).convert("RGB"), strength=STRENGTH); cover = np.asarray(Image.open(old).split()[3].resize(whole.size, Image.BICUBIC))
                Image.fromarray(layered(np.asarray(whole), cover, np.zeros_like(cover), 0)).save(CACHE / f"maps/{n:03}_fhd.png", compress_level=3)
            print(f"  done in {time.time() - t:.0f} s", flush=True)


STRENGTH = 0.0      # FLUX on top of SeedVR2: 0 off; .2 to .3 adds painterly texture but takes four times as long


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else ""
    if "--repaint" in sys.argv: sys.argv.remove("--repaint"); STRENGTH = .25
    if what == "test": tiled(Image.open(sys.argv[2]).convert("RGB"), strength=float(sys.argv[4]) if len(sys.argv) > 4 else STRENGTH).save(sys.argv[3])
    elif what == "maps": maps(sys.argv[2:])
    else: sys.exit(__doc__)
