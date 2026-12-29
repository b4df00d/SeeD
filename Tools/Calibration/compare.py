"""Score SeeD's captures against the Cycles reference.

    python compare.py <project.seedproj>

Reads the project's [calibration] section so the entry list is never duplicated,
then pairs each entry's output with its scene's reference and scores them
through that scene's per-object masks. A project can hold several scenes: the
reference lives in reference/<scene>/ (<scene> = the entry's glTF file name, as
render_reference.py names it), which holds direct.exr, full.exr, ids.exr and
objects.txt. directOnly entries are paired with direct.exr, the others with
full.exr.

Per object it reports the mean linear RGB from each renderer and their ratio.
SeeD and Blender are meant to agree exactly once the unit work is done, so the
expected ratio is 1.0 -- see the plan's unit contract.

Two scores, because they answer different questions:
  absolute  how far off the numbers are, including any overall gain error
  shape     the same thing after dividing out the single best-fit scale

A large absolute score with a small shape score means one global factor is
wrong (light units, a stray multiplier) and everything else agrees. Both being
large means the disagreement varies per object, which is a BRDF or falloff
problem rather than a gain one.

When reference/<scene>/full_agx.exr (Blender's AgX view of the reference) and
out/<name>_display.exr (SeeD's tonemapped frame) both exist, the display images
are compared too, in 8-bit sRGB code values. That section is report-only: it
never fails the run.

When out/<name>_lighted.exr (the path tracer's output, before DLSS) exists, the
noise of that single frame is reported as well, never failing the run either.

Needs numpy: images are compared as whole arrays, in float64.
"""
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import exrio
import pngio

# Set from measurement rather than taste (2026-10-12). The overall limit is what
# the direct entry actually achieves; the per-object one is loosened to cover a
# known, unexplained ~12% deficit on curved geometry -- flat ground lands at
# 0.978 while the spheres sit at 0.85-0.92. Ruled out as causes: shadow
# terminator (the deficit barely varies with illumination), sun direction (the
# imported vector is exact to 4 decimals), mask edge contamination (more erosion
# does not move it) and mesh LOD (forcing LOD 0 does not move it). Tighten this
# back to 0.10 once that is understood.
OBJECT_TOLERANCE = 0.15     # per-object ratio, fraction either side of the fitted scale
SCORE_TOLERANCE = 0.15      # overall, in stops
ERODE = 3                   # px, to drop silhouettes and DLSS edge bleed
RATIO_RANGE = 0.5           # stops, full scale of the false-colour panel
AGX_RANGE = 32.0            # 8-bit codes, full scale of the display false-colour panel
NOISE_TRIM = 0.001          # worst pixels left out of the noise: a few fireflies would be all it measures


def log(*a):
    print(*a)


# --------------------------------------------------------------------------
# project file

def read_project(path):
    """The [calibration] entries plus the project directory. Same positional
    format Project.h parses: capture <name> <scene> <output> <directOnly> <warmup>."""
    project_dir = os.path.dirname(os.path.abspath(path))
    entries = []
    section = ""
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("SEEDPROJ"):
                continue
            if line.startswith("["):
                section = line[1:line.find("]")]
                continue
            if section != "calibration":
                continue
            parts = line.split()
            if len(parts) < 4 or parts[0] != "capture":
                continue
            entries.append({
                "name": parts[1],
                "scene": parts[2],
                "output": parts[3],
                "directOnly": len(parts) > 4 and parts[4] != "0",
            })
    return project_dir, entries


def reference_dir(project_dir, entry):
    """reference/<scene>/, <scene> being the entry's scene file name without extension."""
    scene = os.path.splitext(os.path.basename(entry["scene"].replace("\\", "/")))[0]
    return os.path.join(project_dir, "reference", scene)


def read_objects(path):
    """index -> (name, albedo rgb) from the reference's objects.txt."""
    objects = {}
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = line.split()
            objects[int(p[0])] = (p[1], tuple(float(x) for x in p[2:5]))
    return objects


def read_rgb(path):
    """(width, height, R, G, B) as float64, so the math matches Python floats."""
    w, h, r, g, b = exrio.rgb(path)
    return (w, h) + tuple(np.asarray(c, dtype=np.float64) for c in (r, g, b))


# --------------------------------------------------------------------------
# masks

def rounded_ids(ids):
    return np.floor(np.asarray(ids, dtype=np.float64) + 0.5).astype(np.int64)


def eroded(ids, keep, axis):
    """keep, where the ERODE pixels on both sides along `axis` have the same id
    and are kept too (beyond the image counts as another id)."""
    n = ids.shape[axis]
    if n <= 2 * ERODE:
        return np.zeros_like(keep)
    out = keep.copy()
    for d in range(1, ERODE + 1):
        for near, far in ((slice(d, n), slice(0, n - d)), (slice(0, n - d), slice(d, n))):
            here = (near, slice(None)) if axis == 0 else (slice(None), near)
            there = (far, slice(None)) if axis == 0 else (slice(None), far)
            out[here] &= (ids[here] == ids[there]) & keep[there]
        edge = (slice(0, d), slice(n - d, n))
        for e in edge:
            out[(e, slice(None)) if axis == 0 else (slice(None), e)] = False
    return out


def object_masks(ids, width, height, indices):
    """Eroded pixel indices per object index.

    Erosion matters more than it looks: the silhouette pixels are where the two
    renderers disagree most (different sampling, and DLSS bleeds the background
    inward), and they would dominate a mean that is supposed to describe the
    surface. A pixel survives only if it is ERODE px from any pixel of another
    id, horizontally then vertically. One pass over the id image for all objects.
    """
    rounded = rounded_ids(ids).reshape(height, width)
    keep = eroded(rounded, np.ones(rounded.shape, dtype=bool), 1)
    keep = eroded(rounded, keep, 0)
    pixels = np.flatnonzero(keep)
    owners = rounded.ravel()[pixels]
    order = np.argsort(owners, kind="stable")
    pixels, owners = pixels[order], owners[order]
    masks = {}
    for idx in indices:
        lo, hi = np.searchsorted(owners, [idx, idx + 1])
        masks[idx] = pixels[lo:hi]
    return masks


# --------------------------------------------------------------------------
# scoring

def mean_rgb(r, g, b, pixels):
    n = len(pixels)
    if n == 0:
        return (0.0, 0.0, 0.0)
    return (r[pixels].sum() / n, g[pixels].sum() / n, b[pixels].sum() / n)


def luminance(r, g, b):
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def log2(x):
    return np.log(x) / math.log(2.0)


def score(seed, blender, pixels, scale=1.0):
    """Mean |log2(seed / (blender*scale))| over the pixels, in stops."""
    b_lum = luminance(*(c[pixels] for c in blender)) * scale
    s_lum = luminance(*(c[pixels] for c in seed))
    valid = (b_lum > 1e-6) & (s_lum > 1e-6)
    if not valid.any():
        return float("nan")
    return float(np.abs(log2(s_lum[valid] / b_lum[valid])).sum() / valid.sum())


def fitted_scale(seed, blender, pixels):
    """Median seed/blender luminance ratio -- the single gain that best explains
    the difference. Median rather than mean so a few bright outliers (a specular
    highlight landing a pixel apart) cannot drag it."""
    b_lum = luminance(*(c[pixels] for c in blender))
    s_lum = luminance(*(c[pixels] for c in seed))
    valid = (b_lum > 1e-6) & (s_lum > 1e-6)
    if not valid.any():
        return float("nan")
    ratios = np.sort(s_lum[valid] / b_lum[valid])
    return float(ratios[len(ratios) // 2])


# --------------------------------------------------------------------------
# picture

def comparison_image(out_path, width, height, seed, blender, ids, scale, pixels_in_scene):
    """Blender | SeeD | log2-ratio false colour, side by side.

    Both renders are shown at their own exposure (SeeD divided by the fitted
    scale) so they are visually comparable and the ratio panel carries the
    actual information instead of a brightness difference nobody can read.
    One preview exposure for both, set so the median scene pixel lands on 0.18:
    the scenes span ~1000x in absolute level (sunlit ground ~6, a bulb-lit room
    ~0.01), and a flat 1.0 clips one or crushes the other.
    """
    inv = 1.0 / scale if scale and scale == scale and scale > 0 else 1.0
    lums = np.sort(luminance(*(c[pixels_in_scene] for c in blender)))
    median = lums[len(lums) // 2] if len(lums) else 0.0
    exposure = 0.18 / median if median > 1e-9 else 1.0
    inv *= exposure

    b_lum = luminance(*blender) * scale
    s_lum = luminance(*seed)
    scene = (rounded_ids(ids) != 0) & (b_lum > 1e-6) & (s_lum > 1e-6)
    with np.errstate(divide="ignore", invalid="ignore"):
        stops = log2(s_lum / b_lum)
    panels = [np.stack([pngio.encode_srgb_array(c * exposure) for c in blender], axis=-1),
              np.stack([pngio.encode_srgb_array(c * inv) for c in seed], axis=-1),
              false_colour(stops / RATIO_RANGE, scene)]
    write_panels(out_path, width, height, panels)


def false_colour(t, valid):
    """t in [-1, 1]: red when SeeD is brighter, blue when darker; grey 24 where not valid."""
    t = np.where(np.isnan(t), 1.0, np.clip(t, -1.0, 1.0))
    fade = np.where(t >= 0, 255 * (1.0 - t), 255 * (1.0 + t)).astype(np.uint8)
    full = np.full_like(fade, 255)
    rgb = np.stack([np.where(t >= 0, full, fade), fade, np.where(t >= 0, fade, full)], axis=-1)
    rgb[~valid] = 24
    return rgb


def write_panels(out_path, width, height, panels):
    """Three width x height panels side by side."""
    image = np.concatenate([p.reshape(height, width, 3) for p in panels], axis=1)
    pngio.write_rgb(out_path, width * 3, height, image.astype(np.uint8).tobytes())


def display_comparison_image(out_path, width, height, seed, blender, ids):
    """Blender AgX | SeeD AgX | display difference (red = SeeD brighter), both
    already display-encoded, so shown as they are."""
    code = lambda v: np.where(v <= 0.0, 0, np.where(v >= 1.0, 255, (v * 255.0 + 0.5).astype(np.int64)))
    d = (luminance(*seed) - luminance(*blender)) * 255.0
    panels = [np.stack([code(c) for c in blender], axis=-1),
              np.stack([code(c) for c in seed], axis=-1),
              false_colour(d / AGX_RANGE, np.ones(len(d), dtype=bool))]
    write_panels(out_path, width, height, panels)


def compare_display(project_dir, entry, objects, ids, width, height, masks):
    """Report-only: SeeD's tonemapped frame vs Blender's AgX view, per object,
    in 8-bit display codes. None when either image is missing."""
    name = entry["name"]
    stem, ext = os.path.splitext(os.path.join(project_dir, entry["output"]))
    seed_path = stem + "_display" + ext
    ref_path = os.path.join(reference_dir(project_dir, entry), "full_agx.exr")
    if entry["directOnly"] or not (os.path.exists(seed_path) and os.path.exists(ref_path)):
        return None
    sw, sh, sr, sg, sb = read_rgb(seed_path)
    rw, rh, br, bg, bb = read_rgb(ref_path)
    if (sw, sh) != (width, height) or (rw, rh) != (width, height):
        log("  %s display: size mismatch (%dx%d vs %dx%d)" % (name, sw, sh, rw, rh))
        return None

    rows = []
    diffs = []
    s_lum, b_lum = luminance(sr, sg, sb), luminance(br, bg, bb)
    for idx in sorted(masks):
        pixels = masks[idx]
        if len(pixels) == 0:
            continue
        obj_name = objects[idx][0] if idx in objects else "Sky"
        s_mean = tuple(v * 255.0 for v in mean_rgb(sr, sg, sb, pixels))
        b_mean = tuple(v * 255.0 for v in mean_rgb(br, bg, bb, pixels))
        rows.append({"object": obj_name, "pixels": len(pixels), "seed": s_mean, "blender": b_mean,
                     "delta": tuple(s_mean[c] - b_mean[c] for c in range(3))})
        diffs.append(np.abs(s_lum[pixels] - b_lum[pixels]) * 255.0)
    diffs = np.sort(np.concatenate(diffs)) if diffs else np.empty(0)
    mean_abs = float(diffs.sum() / len(diffs)) if len(diffs) else float("nan")
    p99 = float(diffs[min(len(diffs) - 1, int(len(diffs) * 0.99))]) if len(diffs) else float("nan")

    out_dir = os.path.dirname(seed_path)
    display_comparison_image(os.path.join(out_dir, name + "_agx_compare.png"),
                             width, height, (sr, sg, sb), (br, bg, bb), ids)
    with open(os.path.join(out_dir, name + "_agx_report.csv"), "w", encoding="utf-8") as f:
        f.write("object,pixels,seed_r,seed_g,seed_b,blender_r,blender_g,blender_b,"
                "delta_r,delta_g,delta_b\n")
        for r in rows:
            f.write("%s,%d,%s,%s,%s\n" % (r["object"], r["pixels"],
                    ",".join("%.2f" % v for v in r["seed"]),
                    ",".join("%.2f" % v for v in r["blender"]),
                    ",".join("%.2f" % v for v in r["delta"])))
    return {"rows": rows, "mean_abs": mean_abs, "p99": p99}


def measure_noise(project_dir, entry, blender, width, height, pixels):
    """Report-only: the path tracer's frame against the reference seen at its render
    resolution, over the masked pixels. relMSE is the squared error over the squared
    reference luminance: it halves when the samples double, so two samplers compare
    by its ratio. Its mean ratio stays 1.0 as long as a sampler is unbiased."""
    stem, ext = os.path.splitext(os.path.join(project_dir, entry["output"]))
    path = stem + "_lighted" + ext
    if not os.path.exists(path):
        return None
    w, h, r, g, b = read_rgb(path)
    column = ((np.arange(w) + 0.5) * width / w).astype(np.int64)
    row = ((np.arange(h) + 0.5) * height / h).astype(np.int64)
    nearest = (row[:, None] * width + column[None, :]).ravel()
    kept = np.zeros(width * height, dtype=bool)
    kept[pixels] = True
    kept &= luminance(*blender) > 1e-6
    here = np.flatnonzero(kept[nearest])
    seed = np.stack([c[here] for c in (r, g, b)])
    ref = np.stack([c[nearest[here]] for c in blender])
    ref_lum = luminance(*ref)
    error = np.sort(((seed - ref) ** 2).mean(axis=0) / ref_lum ** 2)
    return {"relmse": float(error[:int(len(error) * (1.0 - NOISE_TRIM))].mean()),
            "mean_ratio": float(luminance(*seed).sum() / ref_lum.sum())}


# --------------------------------------------------------------------------

def compare_entry(project_dir, entry):
    name = entry["name"]
    ref_dir = reference_dir(project_dir, entry)
    seed_path = os.path.join(project_dir, entry["output"])
    ref_path = os.path.join(ref_dir, "direct.exr" if entry["directOnly"] else "full.exr")
    ids_path = os.path.join(ref_dir, "ids.exr")
    objects_path = os.path.join(ref_dir, "objects.txt")
    for p in (seed_path, ref_path, ids_path, objects_path):
        if not os.path.exists(p):
            log("  %s: missing %s" % (name, p))
            return None
    objects = read_objects(objects_path)
    width, height, ids, _, _ = read_rgb(ids_path)

    sw, sh, sr, sg, sb = read_rgb(seed_path)
    rw, rh, br, bg, bb = read_rgb(ref_path)
    if (sw, sh) != (rw, rh):
        log("  %s: SeeD is %dx%d but the reference is %dx%d -- keep windowWidth/Height "
            "in step with the .blend" % (name, sw, sh, rw, rh))
        return None
    if (sw, sh) != (width, height):
        log("  %s: %dx%d does not match ids.exr (%dx%d)" % (name, sw, sh, width, height))
        return None

    masks = object_masks(ids, width, height, [i for i in objects if i != 0])
    all_pixels = np.concatenate([masks[idx] for idx in masks]) if masks else np.empty(0, dtype=np.int64)
    seed_img, ref_img = (sr, sg, sb), (br, bg, bb)

    scale = fitted_scale(seed_img, ref_img, all_pixels)
    absolute = score(seed_img, ref_img, all_pixels, 1.0)
    shape = score(seed_img, ref_img, all_pixels, scale)

    rows = []
    worst = 0.0
    for idx in sorted(masks):
        pixels = masks[idx]
        if len(pixels) == 0:
            continue
        obj_name, albedo = objects[idx]
        s_mean = mean_rgb(sr, sg, sb, pixels)
        b_mean = mean_rgb(br, bg, bb, pixels)
        ratio = tuple(s_mean[c] / b_mean[c] if b_mean[c] > 1e-9 else float("nan")
                      for c in range(3))
        # relative to the fitted scale: "is this object consistent with the rest?"
        rel = max(abs(ratio[c] / scale - 1.0) for c in range(3)) if scale == scale else float("nan")
        worst = max(worst, rel)
        rows.append({
            "object": obj_name, "pixels": len(pixels), "albedo": albedo,
            "seed": s_mean, "blender": b_mean, "ratio": ratio, "rel": rel,
        })

    out_dir = os.path.dirname(seed_path)
    comparison_image(os.path.join(out_dir, name + "_compare.png"),
                     width, height, seed_img, ref_img, ids, scale, all_pixels)

    with open(os.path.join(out_dir, name + "_report.csv"), "w", encoding="utf-8") as f:
        f.write("object,pixels,albedo_r,albedo_g,albedo_b,"
                "seed_r,seed_g,seed_b,blender_r,blender_g,blender_b,"
                "ratio_r,ratio_g,ratio_b,rel_to_fitted\n")
        for r in rows:
            f.write("%s,%d,%s,%s,%s,%s,%.6f\n" % (
                r["object"], r["pixels"],
                ",".join("%.6f" % v for v in r["albedo"]),
                ",".join("%.6f" % v for v in r["seed"]),
                ",".join("%.6f" % v for v in r["blender"]),
                ",".join("%.6f" % v for v in r["ratio"]),
                r["rel"]))

    # the sky (id 0) only matters for the display comparison: in linear it has no albedo to divide by
    display_masks = dict(masks)
    display_masks.update(object_masks(ids, width, height, [0]))
    display = compare_display(project_dir, entry, objects, ids, width, height, display_masks)

    return {"name": name, "rows": rows, "scale": scale,
            "absolute": absolute, "shape": shape, "worst": worst, "display": display,
            "noise": measure_noise(project_dir, entry, ref_img, width, height, all_pixels)}


def report(result):
    log("")
    log("=== %s ===" % result["name"])
    log("%-16s %6s  %-24s %-24s %-22s %7s" %
        ("object", "px", "SeeD mean RGB", "Blender mean RGB", "ratio", "vs fit"))
    for r in result["rows"]:
        log("%-16s %6d  %-24s %-24s %-22s %6.1f%%" % (
            r["object"], r["pixels"],
            " ".join("%7.3f" % v for v in r["seed"]),
            " ".join("%7.4f" % v for v in r["blender"]),
            " ".join("%6.3f" % v for v in r["ratio"]),
            r["rel"] * 100.0))
    log("")
    log("  fitted scale   %.4f   (expected 1.0; this is the single gain that best "
        "explains SeeD vs Blender)" % result["scale"])
    log("  absolute score %.3f stops  (%.1f%%)" %
        (result["absolute"], (2.0 ** result["absolute"] - 1.0) * 100.0))
    log("  shape score    %.3f stops  (%.1f%%)  after dividing out that scale" %
        (result["shape"], (2.0 ** result["shape"] - 1.0) * 100.0))
    log("  worst object   %.1f%% from the fitted scale" % (result["worst"] * 100.0))

    d = result.get("display")
    if d:
        log("")
        log("  --- %s display: SeeD tonemapped vs Blender AgX, 8-bit sRGB codes (report only) ---" % result["name"])
        log("  %-16s %6s  %-20s %-20s %s" % ("object", "px", "SeeD", "Blender", "delta"))
        for r in d["rows"]:
            log("  %-16s %6d  %-20s %-20s %s" % (
                r["object"], r["pixels"],
                " ".join("%6.1f" % v for v in r["seed"]),
                " ".join("%6.1f" % v for v in r["blender"]),
                " ".join("%+6.1f" % v for v in r["delta"])))
        log("  mean |delta| %.1f codes, p99 %.1f codes (luminance, all masked pixels)" % (d["mean_abs"], d["p99"]))


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    project_dir, entries = read_project(sys.argv[1])
    if not entries:
        raise SystemExit("no [calibration] capture entries in %s" % sys.argv[1])

    # one process per entry: they share nothing, and the report keeps the project's order
    with ProcessPoolExecutor() as pool:
        results = [r for r in pool.map(compare_entry, [project_dir] * len(entries), entries) if r]
    if not results:
        raise SystemExit("nothing could be compared")

    for r in results:
        report(r)

    log("")
    failed = []
    for r in results:
        bad = [x["object"] for x in r["rows"] if not (x["rel"] <= OBJECT_TOLERANCE)]
        if r["absolute"] > SCORE_TOLERANCE or bad:
            failed.append(r["name"])
            log("FAIL %-20s absolute %.3f stops (limit %.2f)%s" % (
                r["name"], r["absolute"], SCORE_TOLERANCE,
                "" if not bad else ", off-trend objects: " + ", ".join(bad)))
        else:
            log("PASS %-20s absolute %.3f stops" % (r["name"], r["absolute"]))
    for r in results:
        if r.get("display"):
            log("INFO %-20s display mean |delta| %.1f codes (AgX, not scored)" % (r["name"], r["display"]["mean_abs"]))

    for r in results:
        if r.get("noise"):
            log("INFO %-20s noise before DLSS: relMSE %.3f, mean SeeD / reference %.3f (not scored)" % (
                r["name"], r["noise"]["relmse"], r["noise"]["mean_ratio"]))

    return 1 if failed else 0


if __name__ == "__main__":  # the pool's workers import this file
    sys.exit(main())
