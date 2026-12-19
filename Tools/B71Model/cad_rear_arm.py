"""B7.1 rear lower arm 92527 as a feature-based OpenCASCADE solid (run with the gmsh venv's python):
  python cad_rear_arm.py <out.npz>
Sketch -> extrude -> intersect with the side profile -> fuse the round bosses -> fillet -> bore, all exact B-rep, then
OCC's own tessellation. Arm frame (mm): u along the pin axis (backward), v out from the inner pin axis toward the
outer one (outer pin at v = OV), n normal to both (up), n = 0 on the line through the two pin axes. The build places
it with u shifted so the clevis centre (U_CLEVIS) lands where the hub needs it.
Planform: the isolated part photo (B7.1_part_photos/rear_arm_top.png, scaled pin to pin) read as a sketch of straight
lines with filleted corners, not a pixel trace. Side profile: [RV] p.24, RA_DEPTH of B7.1_build.py."""
import gmsh, math, sys, os
import numpy as np

OV = 78.7
U_CLEVIS = 0.6
OUTLINE = [(-21.3, -3.4), (14.3, -3.4), (14.4, 4.2), (13.4, 9.5), (9.8, 19.5), (9.8, 30.5), (12.6, 35.7), (14.0, 43.5),
           (14.3, 62.2), (17.6, 69.5), (18.3, 81.6), (11.6, 81.6), (11.6, 69.5), (9.0, 65.7), (-7.7, 65.7), (-10.8, 69.5),
           (-10.8, 81.8), (-17.1, 81.8), (-17.1, 66.9), (-14.0, 62.2), (-14.0, 47.9), (-18.1, 36.7), (-20.2, 31.5),
           (-20.2, 4.4), (-21.3, 4.0)]
OUTLINE_R = [1.2, 1.2, 1.0, 3.0, 3.0, 3.0, 3.0, 3.0, 3.0, 3.0, 1.0, 1.0, 2.0, 2.0, 2.0, 2.0, 1.0, 1.0, 3.0, 3.0, 3.0, 3.0,
             3.0, 1.0, 1.0]
WINDOWS = [   # (vertices, corner radius)
    ([(-3.0, 60.0), (7.1, 60.0), (7.1, 57.8), (3.6, 57.4), (3.5, 48.6), (-2.4, 37.6), (-6.6, 48.8), (-3.4, 49.3)], 0.9),
    ([(7.4, 45.0), (7.8, 41.5), (6.3, 36.7), (3.5, 29.4), (3.4, 21.6), (-0.5, 29.5), (-0.5, 31.7)], 0.9),
    ([(-14.1, 15.8), (-14.1, 33.5), (-12.0, 36.6), (-7.5, 36.6), (-5.5, 33.5), (-5.6, 29.6)], 0.9),
    ([(-3.3, 26.2), (3.5, 6.5), (3.0, 3.9), (-10.0, 3.9), (-10.8, 5.5), (-10.8, 13.2)], 0.9),
]
RA_DEPTH = [(0.0, 3.8, -3.8), (9.0, 3.6, -7.8), (23.0, 2.5, -8.8), (38.0, 1.0, -9.5), (48.0, -0.1, -9.7), (55.0, -0.4, -9.7),
            (58.0, 0.1, -9.2), (63.0, 1.2, -7.8), (67.0, 2.1, -6.8), (69.0, 2.6, -6.2), (78.7, 3.5, -3.5)]
# [RV] p.24 grid zoom: the rails' bottom (n under the pin line); the deeper band [RV] draws under |x| 48..77 is not on
# the real part (user)
RAIL_BOT = [(0.0, -3.8), (3.0, -4.05), (13.0, -4.8), (28.0, -5.9), (43.0, -7.3), (58.0, -7.8), (63.0, -7.2), (68.0, -6.4),
            (78.7, -3.5)]
# [RV] p.24 3x grid zoom, 56th pass: the arm's top edge (n over the pin line) -- 0.8 mm under RA_DEPTH's top at v 13..43
TOP = [(0.0, 3.8), (3.0, 3.5), (13.0, 2.55), (23.0, 1.6), (33.0, 0.65), (43.0, -0.2), (48.0, -0.45), (53.0, -0.4),
       (58.0, 0.1), (63.0, 1.2), (67.0, 2.1), (69.0, 2.6), (78.7, 3.5)]
TUBE = (-21.6, 14.2, 3.75)                       # inner tube: u from, u to, radius
EARS = [(-17.1, -10.8), (11.6, 18.3)]            # outer clevis ears (u ranges), bosses of radius EAR_R round the pin
EAR_R, BORE_R = 3.5, 1.6
EDGE_R = {"outer top": 1.8, "outer bottom": 1.0, "window top": 0.8, "window bottom": 0.6}   # moulded edge rounds ([RV]: a crease 1.8 under the rail top)
BEVEL, BOTTOM_R, MIN_CORNER = 2.0, 0.6, 2.5      # user (looking at the real part): ~2 mm bevels on the top edges; sketch corners
                                                 # stay rounder than the bevel or the kernel can't cut it
CHAMFER = {"outer top": 1.5, "outer bottom": 1.5}  # [RV] grid: flat bevel bands on the rails (crisp creases at 31 and 27 mm)
RAIL_V = (7.0, 63.0)                             # the large outer rounds run along the side rails only (not round the tube or the clevis)

occ = gmsh.model.occ


def filleted_loop(pts, radii):
    """Closed polygon (u, v) at n = 0 with each corner rounded: lines + exact circle arcs -> curve loop tag."""
    pts = [np.array(p, float) for p in pts]
    n = len(pts)
    if not isinstance(radii, list):
        radii = [radii] * n
    tan_pts = []
    for i, p in enumerate(pts):
        a, b = pts[i - 1], pts[(i + 1) % n]
        d1, d2 = (a - p) / np.linalg.norm(a - p), (b - p) / np.linalg.norm(b - p)
        ang = math.acos(max(-1.0, min(1.0, float(d1 @ d2))))
        t = radii[i] / math.tan(ang / 2)
        t = min(t, 0.45 * np.linalg.norm(a - p), 0.45 * np.linalg.norm(b - p))
        r = t * math.tan(ang / 2)
        bis = (d1 + d2) / np.linalg.norm(d1 + d2)
        c = p + bis * r / math.sin(ang / 2)
        tan_pts.append((p + d1 * t, c, p + d2 * t))
    pt = lambda q: occ.addPoint(q[0], q[1], 0.0)
    curves = []
    first = None
    prev_end = None
    for i, (t0, c, t1) in enumerate(tan_pts):
        p0, pc, p1 = pt(t0), pt(c), pt(t1)
        if prev_end is not None:
            curves.append(occ.addLine(prev_end, p0))
        else:
            first = p0
        curves.append(occ.addCircleArc(p0, pc, p1))
        prev_end = p1
    curves.append(occ.addLine(prev_end, first))
    return occ.addCurveLoop(curves)


def plain_loop(pts, z):
    p = [occ.addPoint(u, v, z) for u, v in pts]
    return occ.addCurveLoop([occ.addLine(p[i], p[(i + 1) % len(p)]) for i in range(len(p))])


def interp_tab(tab):
    def f(v):
        for (v0, n0), (v1, n1) in zip(tab, tab[1:]):
            if v <= v1 or v1 == tab[-1][0]:
                t = min(1.0, max(0.0, (v - v0) / (v1 - v0)))
                return n0 + (n1 - n0) * t
    return f


def edge_len(e):
    return occ.getMass(1, e)


def edge_z(e):
    t0, t1 = gmsh.model.getParametrizationBounds(1, e)
    x, y, z = gmsh.model.getValue(1, e, [(t0[0] + t1[0]) / 2])
    return y, z


def depth_at(v):
    for (v0, t0, b0), (v1, t1, b1) in zip(RA_DEPTH, RA_DEPTH[1:]):
        if v <= v1 or v1 == RA_DEPTH[-1][0]:
            f = min(1.0, max(0.0, (v - v0) / (v1 - v0)))
            return t0 + (t1 - t0) * f, b0 + (b1 - b0) * f


def seg_dist(p, poly):
    best = 1e9
    for a, b in zip(poly, poly[1:] + poly[:1]):
        a, b = np.array(a), np.array(b)
        t = np.clip((p - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
        best = min(best, float(np.linalg.norm(a + (b - a) * t - p)))
    return best


def edge_kind(e):
    """'outer'/'window' by which sketch loop the edge runs along, 'top'/'bottom' by its height against the profile."""
    t0, t1 = gmsh.model.getParametrizationBounds(1, e)
    x, y, z = gmsh.model.getValue(1, e, [(t0[0] + t1[0]) / 2])
    p = np.array([x, y])
    wd = min(seg_dist(p, w) for w, _ in WINDOWS)
    loop = "outer" if seg_dist(p, OUTLINE) <= wd else "window"
    top, bot = interp_tab(TOP)(y), interp_tab(RAIL_BOT)(y)
    kind = loop + (" top" if abs(z - top) < abs(z - bot) else " bottom")
    return kind if loop == "window" or RAIL_V[0] < y < RAIL_V[1] else "window" + kind[5:]


def side_profile(top=None, bottom=None, flat_bottom=False):
    """(v, n) profile between two smooth B-splines, extruded across the whole arm along u. Default: [RV] RA_DEPTH."""
    top = top or TOP
    bottom = bottom or [(v, b) for v, t, b in RA_DEPTH]
    ext = lambda tab: [(-8.0, tab[0][1])] + tab + [(OV + 8.0, tab[-1][1])]
    tp = [occ.addPoint(-40.0, v, n) for v, n in ext(top)]
    bp = [occ.addPoint(-40.0, v, n) for v, n in reversed(ext(bottom))]
    st = [occ.addLine(a_, b_) for a_, b_ in zip(tp, tp[1:])] if flat_bottom else [occ.addBSpline(tp)]
    sb = [occ.addLine(a_, b_) for a_, b_ in zip(bp, bp[1:])] if flat_bottom else [occ.addBSpline(bp)]
    l1, l2 = occ.addLine(tp[-1], bp[0]), occ.addLine(bp[-1], tp[0])
    s = occ.addPlaneSurface([occ.addCurveLoop(st + [l1] + sb + [l2])])
    return occ.extrude([(2, s)], 80.0, 0, 0)[1][1]


def perimeter_edges(vol):
    occ.synchronize()
    edges = set()
    for d, c in gmsh.model.getBoundary([vol], combined=False, oriented=False, recursive=False):
        for _, e in gmsh.model.getBoundary([(d, c)], combined=False, oriented=False):
            bb = gmsh.model.getBoundingBox(1, abs(e))
            if max(bb[3] - bb[0], bb[4] - bb[1]) > 0.02:     # perimeter edges, not the vertical seams
                edges.add(abs(e))
    return sorted(edges)


def chamfered(vol, edges, dist):
    occ.synchronize()
    faces = [gmsh.model.getAdjacencies(1, e)[0][0] for e in edges]
    for f in (1.0, 0.7, 0.4):
        try:
            m0 = occ.getMass(3, vol[1])
            res = occ.chamfer([vol[1]], edges, faces, [d * f for d in dist], removeVolume=True)
            occ.synchronize()
            print("chamfer result", res, "mass", round(m0, 1), "->", [round(occ.getMass(*r_), 1) for r_ in res])
            print("rails chamfered x", f, "on", len(edges), "edges")
            return res[0]
        except Exception as ex:
            print("rails chamfer x", f, "failed:", str(ex)[:80])
    return vol


def rounded(vol, edges, radii, what):
    for f in (1.0, 0.7, 0.4):
        try:
            res = occ.fillet([vol[1]], edges, [r * f for r in radii], removeVolume=True)
            occ.synchronize()
            print(what, "rounded x", f, "on", len(edges), "edges")
            return res[0]
        except Exception as ex:
            print(what, "fillet x", f, "failed:", str(ex)[:80])
    return vol


PATCH = {}


def bores():
    return [(3, occ.addCylinder(TUBE[0] - 1, 0, 0, TUBE[1] - TUBE[0] + 2, 0, 0, BORE_R)),
            (3, occ.addCylinder(-20.0, OV, 0, 40.0, 0, 0, BORE_R))]


def crease(e):
    """A fold between two profile facets: a straight edge across the arm at one of the profile's v stations."""
    bb = gmsh.model.getBoundingBox(1, e)
    v = (bb[1] + bb[4]) / 2
    return bb[4] - bb[1] < 1e-4 and any(abs(v - v_) < 1e-3 for v_, _ in TOP + RAIL_BOT)


def near_pin(e):
    v, n = edge_z(e)
    return min(math.hypot(v, n), math.hypot(v - OV, n)) < BORE_R + 0.5


def points_inward(vol_tag, tris, pos):
    """True when most sampled triangle normals of a face point into the solid (probe 0.02 mm off each)."""
    pick = tris[np.linspace(0, len(tris) - 1, min(9, len(tris))).astype(int)]
    inward = 0
    for a in pick:
        p = [pos[int(q)] for q in a]
        n = np.cross(p[1] - p[0], p[2] - p[0])
        if np.linalg.norm(n) < 1e-9:
            continue
        c = (p[0] + p[1] + p[2]) / 3 + n / np.linalg.norm(n) * 0.02
        inward += 1 if gmsh.model.isInside(3, vol_tag, list(c)) else -1
    return inward > 0


def main(out):
    gmsh.initialize()
    gmsh.option.setNumber("General.Terminal", 0)
    gmsh.model.add("rear_arm")
    loops = [filleted_loop(OUTLINE, [max(r, MIN_CORNER) for r in OUTLINE_R])] + [filleted_loop(w, max(r, MIN_CORNER)) for w, r in WINDOWS]
    plan = occ.addPlaneSurface(loops)
    occ.translate([(2, plan)], 0, 0, -15.0)
    body = occ.extrude([(2, plan)], 0, 0, 25.0)[1][1]
    rail_bot = interp_tab(RAIL_BOT)
    vol = occ.intersect([(3, body)], [(3, side_profile(None, RAIL_BOT))])[0][0]
    vol = occ.cut([vol], bores())[0][0]
    occ.synchronize()
    edges = [e for e in perimeter_edges(vol) if not near_pin(e) and not crease(e)]
    top = [e for e in edges if edge_kind(e).endswith("top")]
    vol = chamfered(vol, top, [BEVEL] * len(top))
    bot = [e for e in perimeter_edges(vol) if not near_pin(e) and not crease(e) and edge_z(e)[1] < rail_bot(edge_z(e)[0]) + 0.3]
    vol = chamfered(vol, bot, [BEVEL] * len(bot))                   # the bottom bevelled like the top (user)
    # no boolean after the bevels (OCC drops the bevelled body from a fuse): the round parts stay their own solids,
    # overlapping it, each bored on its own
    rounds = [(3, occ.addCylinder(TUBE[0], 0, 0, TUBE[1] - TUBE[0], 0, 0, TUBE[2]))]
    rounds += [(3, occ.addCylinder(u0, OV, 0, u1 - u0, 0, 0, EAR_R)) for u0, u1 in EARS]
    rounds = occ.cut(rounds, bores())[0]
    final = [vol] + rounds
    occ.synchronize()
    print("solids", [(t, round(occ.getMass(d, t), 1)) for d, t in final])
    final = [h for h in occ.healShapes(final, tolerance=1e-5, fixDegenerated=True, fixSmallEdges=True, fixSmallFaces=True,
                                      sewFaces=False, makeSolids=False) if h[0] == 3]
    occ.synchronize()
    surfs = sorted({abs(s_) for d, tg in final for _, s_ in gmsh.model.getBoundary([(d, tg)], oriented=False, recursive=False)})
    empty = surfs
    for lin, ang in ((0.03, 0.3), (0.05, 0.5), (0.02, 0.2), (0.1, 0.6)):     # OCC's tessellator, finer or coarser
        gmsh.model.mesh.clear()
        gmsh.option.setNumber("Mesh.StlLinearDeflection", lin)
        gmsh.option.setNumber("Mesh.StlLinearDeflectionRelative", 0)
        gmsh.option.setNumber("Mesh.StlAngularDeflection", ang)
        gmsh.model.mesh.importStl()
        empty = [s_ for s_ in surfs if not any(len(n_) for n_ in gmsh.model.mesh.getElements(2, s_)[2])]
        print("tessellation", lin, ang, ":", len(empty), "empty faces")
        if not empty:
            break
    for alg in ((1, 5, 6) if empty else ()):         # gmsh's own surface meshers for what OCC's tessellator gave up on
        keep = {}
        for s_ in surfs:
            if s_ not in empty:
                t_, _, n_ = gmsh.model.mesh.getElements(2, s_)
                keep[s_] = [np.asarray(x, np.int64).reshape(-1, 3) for ty, x in zip(t_, n_) if ty == 2]
        nt, nc, _ = gmsh.model.mesh.getNodes()
        PATCH.update(keep=keep, pos=dict(zip(nt.tolist(), nc.reshape(-1, 3))))
        gmsh.model.mesh.clear()
        gmsh.model.setVisibility(gmsh.model.getEntities(), 0, recursive=True)
        gmsh.model.setVisibility([(2, s_) for s_ in empty], 1, recursive=True)
        gmsh.option.setNumber("Mesh.MeshOnlyVisible", 1)
        gmsh.option.setNumber("Mesh.Algorithm", alg)
        gmsh.option.setNumber("Mesh.MeshSizeMin", 0.3)
        gmsh.option.setNumber("Mesh.MeshSizeMax", 1.5)
        gmsh.option.setNumber("Mesh.MeshSizeFromCurvature", 10)
        try:
            gmsh.model.mesh.generate(2)
        except Exception as ex:
            print("gmsh algorithm", alg, "failed:", str(ex)[:80])
        left = [s_ for s_ in empty if not any(len(n_) for n_ in gmsh.model.mesh.getElements(2, s_)[2])]
        print("gmsh algorithm", alg, ":", len(left), "faces still empty")
        if not left:
            break
        gmsh.model.mesh.clear()
        gmsh.model.mesh.importStl()
    else:
        if empty:
            gmsh.finalize()
            raise SystemExit("faces left unmeshed: %s" % empty)
    ntags, ncoords, _ = gmsh.model.mesh.getNodes()
    pos = dict(zip(ntags.tolist(), ncoords.reshape(-1, 3)))
    off = 10 ** 9                                        # node ids of the kept OCC triangles, apart from gmsh's new ones
    for k_, p_ in PATCH.get("pos", {}).items():
        pos[k_ + off] = p_
    V, F, idx = [], [], {}
    for d, tg in final:
        for _, s in gmsh.model.getBoundary([(d, tg)], oriented=False, recursive=False):
            if abs(s) in PATCH.get("keep", {}):
                tris = [t_ + off for t_ in PATCH["keep"][abs(s)]]
            else:
                types, _, nodes = gmsh.model.mesh.getElements(2, abs(s))
                tris = [np.asarray(nd, dtype=np.int64).reshape(-1, 3) for ty, nd in zip(types, nodes) if ty == 2]
            if not tris:
                continue
            tris = np.concatenate(tris)
            if points_inward(tg, tris, pos):                 # each face on its own: the meshers orient faces as they like
                tris = tris[:, ::-1]
            for a in tris:
                tri = []
                for q in a:
                    if q not in idx:
                        idx[q] = len(V)
                        V.append(pos[int(q)])
                    tri.append(idx[q])
                F.append(tri)
    V, F = np.asarray(V, np.float32), np.asarray(F, np.int32)
    vol6 = np.einsum("ij,ij->i", V[F[:, 0]], np.cross(V[F[:, 1]], V[F[:, 2]])).sum()
    np.savez_compressed(out, v=V, f=F, u_clevis=U_CLEVIS, ov=OV)
    print("rear arm", len(V), "verts", len(F), "tris, volume", round(abs(vol6) / 6, 1), "mm3 ->", out)
    gmsh.finalize()


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "B71_rear_arm.npz"))
