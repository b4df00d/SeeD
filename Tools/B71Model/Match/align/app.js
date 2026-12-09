// B7.1 alignment tool (stage 1): manual views + part photos + model overlay + hardpoints, shared alignment.json.
// Camera (orthographic, build frame mm): px = c0 + k * (rt . P), py = c1 - k * (up . P).
"use strict";
const $ = (id) => document.getElementById(id);
const S = {
  views: {}, hp: {}, photos: {}, A: null, geomMtime: 0,
  view: null, zoom: {}, mode: "select", sel: null, activePoint: null, activeAxis: null, activeLayer: null,
  pending: null, dirty: false, saving: false, img: {}, tint: {}, diff: {}, hl: null, drag: null, pan: null,
};
const cv = $("cv"), ctx = cv.getContext("2d");
const uid = (p) => p + "_" + Math.random().toString(36).slice(2, 7);

// ------------------------------------------------------------------ math
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const sub3 = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const add3 = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const mul3 = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
const norm3 = (a) => Math.hypot(a[0], a[1], a[2]);
function project(cam, P) { const [rt, up] = cam.R; return [cam.c[0] + cam.k * dot(rt, P), cam.c[1] - cam.k * dot(up, P)]; }
function solve3(M, b) {                     // Gaussian elimination with pivoting, 3x3
  const a = M.map((r, i) => [...r, b[i]]);
  for (let c = 0; c < 3; c++) {
    let p = c; for (let r = c + 1; r < 3; r++) if (Math.abs(a[r][c]) > Math.abs(a[p][c])) p = r;
    [a[c], a[p]] = [a[p], a[c]];
    if (Math.abs(a[c][c]) < 1e-12) return null;
    for (let r = 0; r < 3; r++) if (r !== c) { const f = a[r][c] / a[c][c]; for (let j = c; j < 4; j++) a[r][j] -= f * a[c][j]; }
  }
  return [a[0][3] / a[0][0], a[1][3] / a[1][1], a[2][3] / a[2][2]];
}
function eigSym3(A) {                        // Jacobi: -> {vals, vecs (columns)}
  const a = A.map((r) => r.slice()); const V = [[1, 0, 0], [0, 1, 0], [0, 0, 1]];
  for (let it = 0; it < 50; it++) {
    let p = 0, q = 1; for (const [i, j] of [[0, 1], [0, 2], [1, 2]]) if (Math.abs(a[i][j]) > Math.abs(a[p][q])) { p = i; q = j; }
    if (Math.abs(a[p][q]) < 1e-14) break;
    const th = 0.5 * Math.atan2(2 * a[p][q], a[q][q] - a[p][p]), c = Math.cos(th), s = Math.sin(th);
    for (let k = 0; k < 3; k++) { const x = a[k][p], y = a[k][q]; a[k][p] = c * x - s * y; a[k][q] = s * x + c * y; }
    for (let k = 0; k < 3; k++) { const x = a[p][k], y = a[q][k]; a[p][k] = c * x - s * y; a[q][k] = s * x + c * y; }
    for (let k = 0; k < 3; k++) { const x = V[k][p], y = V[k][q]; V[k][p] = c * x - s * y; V[k][q] = s * x + c * y; }
  }
  return { vals: [a[0][0], a[1][1], a[2][2]], vecs: V };
}
// least squares sum (a.P - b)^2 over rows + w |P - prior|^2
function lsq(rows, prior, w) {
  const M = [[w, 0, 0], [0, w, 0], [0, 0, w]], r = mul3(prior, w);
  for (const [a, b] of rows) for (let i = 0; i < 3; i++) { r[i] += a[i] * b; for (let j = 0; j < 3; j++) M[i][j] += a[i] * a[j]; }
  return solve3(M, r);
}
function camRows(cam, xy) {                  // the two linear equations one observation gives
  const [rt, up] = cam.R;
  return [[mul3(rt, cam.k), xy[0] - cam.c[0]], [mul3(up, -cam.k), xy[1] - cam.c[1]]];
}
const fvOf = (cam) => cam.R[2];

function hpKeyOf(name) { return name; }
function hpPoint(name) { const h = S.hp[name]; return h ? h.p : null; }
// proposed hardpoints are right-side setup values: "<key>" -> {p}; a left hardpoint is the mirror (x -> -x)
const hpSplit = (name) => { const i = name.lastIndexOf(" "); return [name.slice(0, i), name.slice(i + 1)]; };
const mirX = (v, side) => side === "L" ? [-v[0], v[1], v[2]] : v.slice();
function hpProp(name) { const [key, side] = hpSplit(name), pr = S.A?.proposed_hardpoints?.[key]; return pr && pr.p ? mirX(pr.p, side) : null; }
function hpEff(name) { return hpProp(name) || hpPoint(name); }     // where the hardpoint is drawn: proposal if any
function hpAxis(name) {                      // axis hardpoint "rearLowerAxis R" -> {p0 (base), d}; follows a moved base
  const h = S.hp[name]; if (!h || !h.axis_of) return null;
  const side = name.split(" ").pop(), bn = h.axis_of + " " + side, base = S.hp[bn];
  if (!base) return null; const d = sub3(h.p, base.p); return { p0: hpEff(bn), d: mul3(d, 1 / norm3(d)) };
}
function dragHardpoint(name, q) {            // move in this view's plane, keeping the depth along the view direction
  const v = S.views[S.view], cam = v.cam, [key, side] = hpSplit(name), P = hpEff(name);
  const a = (q[0] - cam.c[0]) / cam.k, b = (cam.c[1] - q[1]) / cam.k;
  const da = a - dot(cam.R[0], P), db = b - dot(cam.R[1], P);
  const Pn = add3(P, add3(mul3(cam.R[0], da), mul3(cam.R[1], db)));
  S.A.proposed_hardpoints = S.A.proposed_hardpoints || {};
  const pr = S.A.proposed_hardpoints[key] || { orig: mirX(S.hp[key + " R"] ? S.hp[key + " R"].p : mirX(hpPoint(name), side), "R").map((c) => +c.toFixed(4)), views: [] };
  pr.p = mirX(Pn, side).map((c) => +c.toFixed(4)); pr.status = "proposed";
  if (!pr.views.includes(S.view)) pr.views.push(S.view);
  pr.from = "dragged in " + pr.views.join(", ");
  S.A.proposed_hardpoints[key] = pr;
}

// mirrored observations: a point clicked in a view of the car's OTHER side (RV_p24 shows the left rear corner, RC_p15
// the right one). The car is symmetric, so that view sees the point mirrored (x -> -x): use the camera with its
// rows' x components negated. pt.mirror = [view names].
const mirR = (R) => R.map((r) => [-r[0], r[1], r[2]]);
const mirCam = (cam) => ({ R: mirR(cam.R), k: cam.k, c: cam.c });
const isMir = (pt, vn) => !!(pt.mirror && pt.mirror.includes(vn));
const ptCam = (pt, vn) => isMir(pt, vn) ? mirCam(S.views[vn].cam) : S.views[vn].cam;
function solvePoint(pt) {
  const rows = [], used = [];
  for (const [vn, xy] of Object.entries(pt.obs || {})) {
    const v = S.views[vn]; if (!v || !v.cam) continue; rows.push(...camRows(ptCam(pt, vn), xy)); used.push(vn);
  }
  const prior = (pt.hardpoint && hpPoint(pt.hardpoint)) || pt.P || [0, 0, 0];
  if (!used.length) { pt.P = null; pt.res = {}; pt.info = "no observation"; return; }
  // views looking (nearly) the same way leave the depth free: a weak pull to the prior fixes it
  const P = lsq(rows, prior, 1e-6); pt.P = P;
  const fvs = used.map((vn) => fvOf(ptCam(pt, vn)));
  let spread = 0; for (const a of fvs) for (const b of fvs) spread = Math.max(spread, norm3(sub3(a, b)));
  pt.ray = used.length === 1 || spread < 0.2 ? fvs[0] : null;       // depth unknown: a ray along that view direction
  pt.info = pt.ray ? (used.length === 1 ? "1 view: " : "views look the same way: ") + `depth ${pt.hardpoint ? "from the hardpoint" : "unknown"}; other views show the ray` : `${used.length} views`;
  pt.res = {};
  for (const vn of used) { const v = S.views[vn], q = project(ptCam(pt, vn), P), o = pt.obs[vn]; pt.res[vn] = Math.hypot(q[0] - o[0], q[1] - o[1]) / v.cam.k; }
}

function solveAxis(ax) {
  const rows = [], used = [];
  for (const [vn, seg] of Object.entries(ax.obs || {})) {
    const v = S.views[vn]; if (!v || !v.cam || !seg || seg.length < 2) continue;
    const [p, q] = seg, L = Math.hypot(q[0] - p[0], q[1] - p[1]); if (L < 1e-6) continue;
    const n = [-(q[1] - p[1]) / L, (q[0] - p[0]) / L], c = n[0] * p[0] + n[1] * p[1];
    const [rt, up] = v.cam.R, k = v.cam.k;
    rows.push([[k * (n[0] * rt[0] - n[1] * up[0]), k * (n[0] * rt[1] - n[1] * up[1]), k * (n[0] * rt[2] - n[1] * up[2])], c - n[0] * v.cam.c[0] - n[1] * v.cam.c[1]]);
    used.push(vn);
  }
  ax.res = {};
  const hpa = ax.hardpoint ? hpAxis(ax.hardpoint) : null;
  if (rows.length < 2) { ax.d = null; ax.P0 = null; ax.info = rows.length ? "1 view: add another" : "no observation"; return; }
  const M = [[0, 0, 0], [0, 0, 0], [0, 0, 0]];
  for (const [a] of rows) for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++) M[i][j] += a[i] * a[j];
  const e = eigSym3(M); let i0 = 0; for (let i = 1; i < 3; i++) if (e.vals[i] < e.vals[i0]) i0 = i;
  let d = [e.vecs[0][i0], e.vecs[1][i0], e.vecs[2][i0]];
  const ref = hpa ? hpa.d : ax.d; if (ref && dot(d, ref) < 0) d = mul3(d, -1);
  const sorted = e.vals.slice().sort((a, b) => a - b);
  const prior = hpa ? hpa.p0 : (ax.P0 || [0, 0, 0]);
  let P0 = lsq(rows, prior, 1e-6);
  P0 = add3(P0, mul3(d, dot(sub3(prior, P0), d)));            // the point of the line nearest the prior
  ax.d = d; ax.P0 = P0; ax.info = sorted[1] < 1e-6 * sorted[2] ? "views too alike: direction unsure" : `${rows.length} views`;
  for (const vn of used) {
    const v = S.views[vn], [p, q] = ax.obs[vn];
    const a = project(v.cam, P0), b = project(v.cam, add3(P0, mul3(d, 10)));
    const ang = Math.atan2(b[1] - a[1], b[0] - a[0]) - Math.atan2(q[1] - p[1], q[0] - p[0]);
    let deg = ((ang * 180 / Math.PI) % 180 + 270) % 180 - 90;
    const L = Math.hypot(q[0] - p[0], q[1] - p[1]), n = [-(q[1] - p[1]) / L, (q[0] - p[0]) / L];
    const mid = [(p[0] + q[0]) / 2, (p[1] + q[1]) / 2];
    // offset of the fitted line from the clicked segment's midpoint
    const t = [(b[0] - a[0]), (b[1] - a[1])], tl = Math.hypot(...t) || 1;
    const off = Math.abs(((mid[0] - a[0]) * t[1] - (mid[1] - a[1]) * t[0]) / tl);
    ax.res[vn] = { deg, mm: off / v.cam.k };
  }
}

// photo layer transform: ref = piv_ref + R(rot) [[sx, sh],[0, sy]] (img - piv_img)
function layerM(L) {
  const r = L.rot * Math.PI / 180, c = Math.cos(r), s = Math.sin(r);
  const a = c * L.sx, b = s * L.sx, cc = c * L.sh - s * L.sy, d = s * L.sh + c * L.sy;   // columns (a,b), (cc,d)
  const e = L.piv_ref[0] - a * L.piv_img[0] - cc * L.piv_img[1], f = L.piv_ref[1] - b * L.piv_img[0] - d * L.piv_img[1];
  return [a, b, cc, d, e, f];                // canvas setTransform order
}
const applyM = (M, p) => [M[0] * p[0] + M[2] * p[1] + M[4], M[1] * p[0] + M[3] * p[1] + M[5]];
function invM(M) { const [a, b, c, d, e, f] = M, det = a * d - b * c; return [d / det, -b / det, -c / det, a / det, (c * f - d * e) / det, (b * e - a * f) / det]; }

// pixel map of view a -> view b through the plane both cameras see (they must look the same way)
function viewMap(a, b) {
  const ca = S.views[a].cam, cb = S.views[b].cam;
  if (Math.abs(dot(ca.R[2], cb.R[2])) < 0.999) return null;
  const f = (p) => { const P = add3(mul3(ca.R[0], (p[0] - ca.c[0]) / ca.k), mul3(ca.R[1], (ca.c[1] - p[1]) / ca.k)); return project(cb, P); };
  const o = f([0, 0]), ex = f([1, 0]), ey = f([0, 1]);
  return [ex[0] - o[0], ex[1] - o[1], ey[0] - o[0], ey[1] - o[1], o[0], o[1]];
}
function setLayerFromM(L, M, piv_img) {       // M (canvas order) -> pivot / rot / sx / sy / sh
  L.piv_img = piv_img; L.piv_ref = applyM(M, piv_img);
  const sx = Math.hypot(M[0], M[1]), r = Math.atan2(M[1], M[0]), c = Math.cos(r), s = Math.sin(r);
  L.rot = r * 180 / Math.PI; L.sx = sx; L.sh = c * M[2] + s * M[3]; L.sy = -s * M[2] + c * M[3];
}
function placeFromCams(L) {
  const M = viewMap(L.source_view, L.view); if (!M) return "the two views do not look the same way: no 2D map between them";
  const sz = S.views[L.source_view].size; setLayerFromM(L, M, [sz[0] / 2, sz[1] / 2]);
  L.cam_M = M.map((x) => +x.toFixed(6)); return "placed from the cameras";
}
function solveN(M, b) {
  const n = b.length, a = M.map((r, i) => [...r, b[i]]);
  for (let c = 0; c < n; c++) {
    let p = c; for (let r = c + 1; r < n; r++) if (Math.abs(a[r][c]) > Math.abs(a[p][c])) p = r;
    [a[c], a[p]] = [a[p], a[c]]; if (Math.abs(a[c][c]) < 1e-12) return null;
    for (let r = 0; r < n; r++) if (r !== c) { const f = a[r][c] / a[c][c]; for (let j = c; j <= n; j++) a[r][j] -= f * a[c][j]; }
  }
  return a.map((r, i) => r[n] / r[i]);
}
// the camera of view `mv` that maps its pixels like M (mv px -> fv px) with view `fv`'s camera as it is
function proposeCam(mv, fvn, M, keepRot, L) {
  const m = S.views[mv], f = S.views[fvn]; const c0 = m.cam0 || m.cam, cf = f.cam;
  if (Math.abs(dot(c0.R[2], cf.R[2])) < 0.999) return "the two views do not look the same way";
  const rows = [], W = m.size[0], H = m.size[1], obs = [];
  for (let i = 0; i <= 4; i++) for (let j = 0; j <= 4; j++) {
    const p = [W * i / 4, H * j / 4], q = applyM(M, p);
    const P = add3(mul3(cf.R[0], (q[0] - cf.c[0]) / cf.k), mul3(cf.R[1], (cf.c[1] - q[1]) / cf.k));
    obs.push([p, dot(c0.R[0], P), dot(c0.R[1], P)]);
  }
  let k, th = 0, cx, cy;
  if (keepRot) {             // x = cx + k a ; y = cy - k b
    const A = [[0, 0, 0], [0, 0, 0], [0, 0, 0]], r = [0, 0, 0];
    for (const [p, a, b] of obs) for (const [row, y] of [[[a, 1, 0], p[0]], [[-b, 0, 1], p[1]]]) for (let i = 0; i < 3; i++) { r[i] += row[i] * y; for (let j = 0; j < 3; j++) A[i][j] += row[i] * row[j]; }
    [k, cx, cy] = solveN(A, r);
  } else {                   // x = cx + al a + be b ; y = cy + be a - al b
    const A = [[0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0], [0, 0, 0, 0]], r = [0, 0, 0, 0];
    for (const [p, a, b] of obs) for (const [row, y] of [[[a, b, 1, 0], p[0]], [[-b, a, 0, 1], p[1]]]) for (let i = 0; i < 4; i++) { r[i] += row[i] * y; for (let j = 0; j < 4; j++) A[i][j] += row[i] * row[j]; }
    const [al, be, X, Y] = solveN(A, r); k = Math.hypot(al, be); th = Math.atan2(be, al); cx = X; cy = Y;
  }
  const c = Math.cos(th), s = Math.sin(th), [rt, up, fw] = c0.R;
  const cam = { R: [add3(mul3(rt, c), mul3(up, s)), add3(mul3(rt, -s), mul3(up, c)), fw.slice()], k, c: [cx, cy] };
  let res = 0; for (const [p, a, b] of obs) { const P = add3(mul3(c0.R[0], a), mul3(c0.R[1], b)), q = project(cam, P); res = Math.max(res, Math.hypot(q[0] - p[0], q[1] - p[1])); }
  const round = (x, n) => +x.toFixed(n);
  S.A.proposed_cams = S.A.proposed_cams || {};
  S.A.proposed_cams[mv] = { cam: { R: cam.R.map((r) => r.map((x) => round(x, 9))), k: round(k, 6), c: [round(cx, 3), round(cy, 3)] },
    old: { k: c0.k, c: c0.c }, roll_deg: round(th * 180 / Math.PI, 4), scale_pct: round((k / c0.k - 1) * 100, 3),
    shift_px: [round(cx - c0.c[0], 2), round(cy - c0.c[1], 2)], fit_res_px: round(res, 2), keep_rotation: keepRot,
    from: `layer "${L.label}" (${(L.pairs || []).length} pairs), ${fvn} camera kept`, status: "proposed" };
  return `${mv}: scale ${S.A.proposed_cams[mv].scale_pct}%, shift ${S.A.proposed_cams[mv].shift_px.join(", ")} px${keepRot ? "" : ", roll " + S.A.proposed_cams[mv].roll_deg + " deg"} (layer anisotropy leaves ${round(res, 1)} px)`;
}
// cam_pairs[view] = [{hp, ref: [px, py], pin}] : the model's hardpoint <-> where the manual draws it.
// Fits the view's camera (from its views.json rotation) like a layer's similarity fit; a pin is (nearly) exact.
// The observations a view's camera can be fitted to:
//  - its hardpoint pairs (cam_pairs): the model's 3D point, both screen axes known;
//  - points (Point tool) clicked in this view AND in other views: their 3D position from the OTHER views only. Only
//    the screen axes those views pin down are used: RC_p15 (top) gives x and z, so on RV_p24 (rear) a shared point
//    fits the camera along x (scale + x shift) and leaves its y shift to other data (hardpoint pairs, a 3rd view).
function camObs(vn, usePts) {
  const v = S.views[vn], c0 = v.cam0, out = [];
  for (const p of (S.A.cam_pairs?.[vn] || [])) { if (!p.ref || !S.hp[p.hp]) continue; const P = hpEff(p.hp); out.push({ q: p.ref, a: dot(c0.R[0], P), b: dot(c0.R[1], P), ha: true, hb: true, w: p.pin ? 1e4 : 1, src: "hp " + p.hp }); }
  if (usePts) for (const pt of S.A.points) {
    const o = pt.obs?.[vn]; if (!o) continue;
    const rows = [], views = [];
    for (const [wn, xy] of Object.entries(pt.obs)) { if (wn === vn || !S.views[wn]?.cam) continue; rows.push(...camRows(ptCam(pt, wn), xy)); views.push(wn + (isMir(pt, wn) ? " mirrored" : "")); }
    if (!rows.length) continue;
    const prior = (pt.hardpoint && hpEff(pt.hardpoint)) || pt.P || [0, 0, 0];
    const P = lsq(rows, prior, 1e-6); if (!P) continue;
    const M = [[0, 0, 0], [0, 0, 0], [0, 0, 0]]; for (const [a] of rows) for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++) M[i][j] += a[i] * a[j];
    const e = eigSym3(M), mx = Math.max(...e.vals), nulls = [0, 1, 2].filter((i) => e.vals[i] < 1e-6 * mx).map((i) => [e.vecs[0][i], e.vecs[1][i], e.vecs[2][i]]);
    const known = (d) => nulls.every((n) => Math.abs(dot(d, n)) < 0.1);
    const R = isMir(pt, vn) ? mirR(c0.R) : c0.R;
    const ha = known(R[0]), hb = known(R[1]); if (!ha && !hb) continue;
    out.push({ q: o, a: dot(R[0], P), b: dot(R[1], P), ha, hb, w: 1, src: `point ${pt.label}${isMir(pt, vn) ? " mirrored here" : ""} (${views.join(", ")}${ha && hb ? "" : ha ? ": horizontal only" : ": vertical only"})` });
  }
  return out;
}
function fitCamPairs(vn, keepRot, usePts = S.usePts !== false) {
  const v = S.views[vn], c0 = v.cam0, obs = camObs(vn, usePts);
  const nx = obs.filter((o) => o.ha).length, ny = obs.filter((o) => o.hb).length;
  const rul = (S.A.rulers || []).filter((r) => r.view === vn && r.mm > 0 && r.a && r.b);
  if (nx + ny + rul.length < 1 || (nx + ny < 3 && !rul.length)) return null;
  const RW = 4;                               // a ruler's px error weighs like 4 point px (a measured length)
  const PR = 1e-6;                            // weak pull to the current camera: what the data leaves free stays put
  let k, th = 0, cx, cy;
  if (keepRot) {
    const A = [[PR, 0, 0], [0, PR, 0], [0, 0, PR]], r = [PR * c0.k, PR * c0.c[0], PR * c0.c[1]];
    for (const o of obs) for (const [ok, row, y] of [[o.ha, [o.a, 1, 0], o.q[0]], [o.hb, [-o.b, 0, 1], o.q[1]]]) {
      if (!ok) continue; for (let i = 0; i < 3; i++) { r[i] += o.w * row[i] * y; for (let j = 0; j < 3; j++) A[i][j] += o.w * row[i] * row[j]; }
    }
    for (const u of rul) { const L = Math.hypot(u.b[0] - u.a[0], u.b[1] - u.a[1]); A[0][0] += RW * u.mm * u.mm; r[0] += RW * u.mm * L; }
    if (!obs.length) {                        // rulers only: scale about the view's world origin (car centre / ground)
      const kk = r[0] / A[0][0]; k = kk; cx = c0.c[0]; cy = c0.c[1];
    } else { const s = solveN(A, r); if (!s) return null; [k, cx, cy] = s; }
  } else {                                    // roll needs both screen axes of a point
    const A = [[PR, 0, 0, 0], [0, PR, 0, 0], [0, 0, PR, 0], [0, 0, 0, PR]], r = [PR * c0.k, 0, PR * c0.c[0], PR * c0.c[1]];
    for (const o of obs) { if (!(o.ha && o.hb)) continue;
      for (const [row, y] of [[[o.a, o.b, 1, 0], o.q[0]], [[-o.b, o.a, 0, 1], o.q[1]]]) for (let i = 0; i < 4; i++) { r[i] += o.w * row[i] * y; for (let j = 0; j < 4; j++) A[i][j] += o.w * row[i] * row[j]; } }
    for (const u of rul) { const L = Math.hypot(u.b[0] - u.a[0], u.b[1] - u.a[1]); A[0][0] += RW * u.mm * u.mm; r[0] += RW * u.mm * L; }   // small roll: alpha ~ k
    const s = solveN(A, r); if (!s) return null; const [al, be, X, Y] = s; k = Math.hypot(al, be); th = Math.atan2(be, al); cx = X; cy = Y;
  }
  const c = Math.cos(th), s = Math.sin(th), [rt, up, fw] = c0.R;
  const cam = { R: [add3(mul3(rt, c), mul3(up, s)), add3(mul3(rt, -s), mul3(up, c)), fw.slice()], k, c: [cx, cy], th };
  let res = 0; for (const o of obs) { const P = add3(mul3(rt, o.a), mul3(up, o.b)), q = project(cam, P);
    const d = Math.hypot(o.ha ? q[0] - o.q[0] : 0, o.hb ? q[1] - o.q[1] : 0) / k; o.res = d; res = Math.max(res, d); }
  cam.res = res; cam.nobs = obs.length; cam.nrul = rul.length; cam.free = [nx ? "" : "x shift", ny ? "" : "y shift"].filter(Boolean);
  return cam;
}
function proposeCamFromPairs(vn, keepRot) {
  const v = S.views[vn], c0 = v.cam0, cam = fitCamPairs(vn, keepRot);
  if (!cam) return "need 2 hardpoint pairs, shared points or a ruler in this view";
  const prs = S.A.cam_pairs?.[vn] || [], res = cam.res, npts = cam.nobs - prs.length;
  const round = (x, n) => +x.toFixed(n);
  S.A.proposed_cams = S.A.proposed_cams || {};
  S.A.proposed_cams[vn] = { cam: { R: cam.R.map((r) => r.map((x) => round(x, 9))), k: round(cam.k, 6), c: [round(cam.c[0], 3), round(cam.c[1], 3)] },
    old: { k: c0.k, c: c0.c }, roll_deg: round(cam.th * 180 / Math.PI, 4), scale_pct: round((cam.k / c0.k - 1) * 100, 3),
    shift_px: [round(cam.c[0] - c0.c[0], 2), round(cam.c[1] - c0.c[1], 2)], fit_res_px: round(res * cam.k, 2), keep_rotation: keepRot,
    from: `${prs.length} hardpoint pairs${prs.some((p) => p.pin) ? " (pinned)" : ""}${npts ? ` + ${npts} shared points` : ""}${cam.nrul ? ` + ${cam.nrul} rulers` : ""}, worst ${round(res, 2)} mm${cam.free.length ? " (" + cam.free.join(", ") + " not constrained)" : ""}`, status: "proposed" };
  S.previewCams = true; $("previewCams").checked = true;
  return `${vn}: scale ${S.A.proposed_cams[vn].scale_pct}%, shift ${S.A.proposed_cams[vn].shift_px.join(", ")} px${keepRot ? "" : ", roll " + S.A.proposed_cams[vn].roll_deg + " deg"}, worst pair ${round(res, 2)} mm`;
}
function applyCamPreview() {                 // views draw with their proposed camera when the preview is on
  for (const [n, v] of Object.entries(S.views)) {
    v.cam0 = v.cam0 || v.cam;
    const pc = S.A.proposed_cams?.[n]; v.cam = S.previewCams && pc ? pc.cam : v.cam0;
  }
}

function fitLayer(L) {
  const prs = (L.pairs || []).filter((p) => p.img && p.ref);
  if (!prs.length) return "no pairs";
  const pin = prs.find((p) => p.pin);
  let pi, pr;
  if (pin) { pi = pin.img; pr = pin.ref; }
  else { pi = [0, 0]; pr = [0, 0]; for (const p of prs) { pi[0] += p.img[0] / prs.length; pi[1] += p.img[1] / prs.length; pr[0] += p.ref[0] / prs.length; pr[1] += p.ref[1] / prs.length; } }
  const D = prs.filter((p) => p !== pin).map((p) => [[p.img[0] - pi[0], p.img[1] - pi[1]], [p.ref[0] - pr[0], p.ref[1] - pr[1]]]);
  const eqs = 2 * D.length - (pin ? 0 : 2);        // the centroid takes 2 equations when nothing is pinned
  const need = { similarity: 2, scale_xy: 3, affine: 4 }[L.fit] || 0;
  if (L.fit === "manual") return "manual";
  if (eqs < need) return `need ${Math.ceil((need - eqs) / 2)} more pair(s) for ${L.fit}${pin ? "" : " (or pin one)"}`;
  L.piv_img = pi; L.piv_ref = pr;
  if (L.fit === "similarity") {
    let re = 0, im = 0, n = 0;
    for (const [d, q] of D) { re += d[0] * q[0] + d[1] * q[1]; im += d[0] * q[1] - d[1] * q[0]; n += d[0] * d[0] + d[1] * d[1]; }
    const s = Math.hypot(re, im) / n; L.rot = Math.atan2(im, re) * 180 / Math.PI; L.sx = s; L.sy = s; L.sh = 0;
  } else if (L.fit === "scale_xy") {
    const cost = (rd) => {
      const c = Math.cos(rd), s = Math.sin(rd); let nx = 0, dx = 0, ny = 0, dy = 0;
      for (const [d, q] of D) { const qx = c * q[0] + s * q[1], qy = -s * q[0] + c * q[1]; nx += qx * d[0]; dx += d[0] * d[0]; ny += qy * d[1]; dy += d[1] * d[1]; }
      const sx = dx > 1e-9 ? nx / dx : 1, sy = dy > 1e-9 ? ny / dy : 1; let e = 0;
      for (const [d, q] of D) { const qx = c * q[0] + s * q[1], qy = -s * q[0] + c * q[1]; e += (qx - sx * d[0]) ** 2 + (qy - sy * d[1]) ** 2; }
      return [e, sx, sy];
    };
    let best = 0, be = Infinity;
    for (let a = -180; a < 180; a += 1) { const e = cost(a * Math.PI / 180)[0]; if (e < be) { be = e; best = a; } }
    let lo = best - 1, hi = best + 1;
    for (let i = 0; i < 60; i++) { const m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3; if (cost(m1 * Math.PI / 180)[0] < cost(m2 * Math.PI / 180)[0]) hi = m2; else lo = m1; }
    const r = (lo + hi) / 2, [, sx, sy] = cost(r * Math.PI / 180);
    L.rot = r; L.sx = sx; L.sy = sy; L.sh = 0;
  } else if (L.fit === "affine") {
    let sdd = [0, 0, 0], sq = [[0, 0], [0, 0]];
    for (const [d, q] of D) { sdd[0] += d[0] * d[0]; sdd[1] += d[0] * d[1]; sdd[2] += d[1] * d[1]; sq[0][0] += q[0] * d[0]; sq[0][1] += q[0] * d[1]; sq[1][0] += q[1] * d[0]; sq[1][1] += q[1] * d[1]; }
    const det = sdd[0] * sdd[2] - sdd[1] * sdd[1]; if (Math.abs(det) < 1e-9) return "pairs are collinear";
    const iv = [[sdd[2] / det, -sdd[1] / det], [-sdd[1] / det, sdd[0] / det]];
    const A = [[sq[0][0] * iv[0][0] + sq[0][1] * iv[1][0], sq[0][0] * iv[0][1] + sq[0][1] * iv[1][1]],
               [sq[1][0] * iv[0][0] + sq[1][1] * iv[1][0], sq[1][0] * iv[0][1] + sq[1][1] * iv[1][1]]];
    const sx = Math.hypot(A[0][0], A[1][0]), r = Math.atan2(A[1][0], A[0][0]), c = Math.cos(r), s = Math.sin(r);
    L.rot = r * 180 / Math.PI; L.sx = sx; L.sh = c * A[0][1] + s * A[1][1]; L.sy = -s * A[0][1] + c * A[1][1];
  }
  return "fitted";
}
function pairResiduals(L) {
  const M = layerM(L), k = S.views[L.view]?.cam?.k || 1;
  return (L.pairs || []).map((p) => { if (!p.img || !p.ref) return null; const q = applyM(M, p.img); return Math.hypot(q[0] - p.ref[0], q[1] - p.ref[1]) / k; });
}

// ------------------------------------------------------------------ images
function loadImg(url) {
  if (S.img[url]) return S.img[url];
  const im = new Image(); im.onload = () => { im.ok = true; draw(); }; im.onerror = () => { im.bad = true; draw(); }; im.src = url;
  S.img[url] = im; return im;
}
const refUrl = (vn) => "/ref/" + encodeURIComponent(S.views[vn].ref);
const edgesUrl = (vn) => `/edges/${encodeURIComponent(vn)}?g=${S.geomMtime}` + (S.views[vn].cam !== S.views[vn].cam0 ? "&cam=" + encodeURIComponent(JSON.stringify(S.views[vn].cam)) : "");
const shadeUrl = (vn) => `/shade/${encodeURIComponent(vn)}?t=${S.views[vn].shade_mtime}`;
const photoUrl = (f) => "/photo/" + encodeURIComponent(f);
const srcUrl = (L) => L.source_view ? refUrl(L.source_view) : photoUrl(L.image);
const srcName = (L) => L.source_view ? "view " + L.source_view : L.image;

function grayData(im, w, h) {
  const c = document.createElement("canvas"); c.width = w; c.height = h; const x = c.getContext("2d");
  x.fillStyle = "#fff"; x.fillRect(0, 0, w, h); x.drawImage(im, 0, 0); const d = x.getImageData(0, 0, w, h).data;
  const g = new Uint8Array(w * h); for (let i = 0; i < g.length; i++) g[i] = (d[4 * i] + d[4 * i + 1] + d[4 * i + 2]) / 3; return g;
}
function tinted(L) {                         // the photo's part pixels (< thr) as a blue layer, the rest transparent
  const key = srcUrl(L) + "|" + L.thr, im = loadImg(srcUrl(L));
  if (!im.ok) return null; if (S.tint[key]) return S.tint[key];
  const c = document.createElement("canvas"); c.width = im.width; c.height = im.height; const x = c.getContext("2d");
  x.drawImage(im, 0, 0); const id = x.getImageData(0, 0, c.width, c.height), d = id.data;
  for (let i = 0; i < d.length; i += 4) {
    const g = (d[i] + d[i + 1] + d[i + 2]) / 3;
    if (g < L.thr) { d[i] = 40 + g * 0.25; d[i + 1] = 110 + g * 0.25; d[i + 2] = 255; d[i + 3] = 255; } else d[i + 3] = 0;
  }
  x.putImageData(id, 0, 0); S.tint[key] = c; return c;
}
// diff of a placed photo vs the manual: orange = photo part on the manual's background, green = manual ink next to the
// photo part but not covered by it (inside 4 px of the part: the photo's windows show the parts behind, ignored there)
function refGray(vn) {
  const v = S.views[vn]; if (v._gray) return v._gray; const im = loadImg(refUrl(vn)); if (!im.ok) return null;
  v._gray = grayData(im, im.width, im.height); return v._gray;
}
function diffScore(L, M, roi, wantImage) {
  const v = S.views[L.view], im = loadImg(srcUrl(L)), rg = refGray(L.view);
  if (!im.ok || !rg) return null;
  const W = v.size[0], H = v.size[1];
  let [x0, y0, x1, y1] = roi || [0, 0, W, H]; x0 = Math.max(0, x0 | 0); y0 = Math.max(0, y0 | 0); x1 = Math.min(W, x1 | 0); y1 = Math.min(H, y1 | 0);
  const w = x1 - x0, h = y1 - y0; if (w <= 0 || h <= 0) return null;
  const c = S._dc || (S._dc = document.createElement("canvas")); c.width = w; c.height = h; const x = c.getContext("2d", { willReadFrequently: true });
  x.setTransform(1, 0, 0, 1, 0, 0); x.fillStyle = "#fff"; x.fillRect(0, 0, w, h);
  x.setTransform(M[0], M[1], M[2], M[3], M[4] - x0, M[5] - y0); x.drawImage(im, 0, 0);
  const d = x.getImageData(0, 0, w, h).data, part = new Uint8Array(w * h), near = new Uint8Array(w * h), tmp = new Uint8Array(w * h);
  for (let i = 0; i < part.length; i++) part[i] = (d[4 * i] + d[4 * i + 1] + d[4 * i + 2]) / 3 < L.thr ? 1 : 0;
  const R = 4;                               // dilation, separable box
  for (let yy = 0; yy < h; yy++) { let run = -1e9; for (let xx = 0; xx < w; xx++) { if (part[yy * w + xx]) run = xx; tmp[yy * w + xx] = xx - run <= R ? 1 : 0; }
    run = 1e9; for (let xx = w - 1; xx >= 0; xx--) { if (part[yy * w + xx]) run = xx; if (run - xx <= R) tmp[yy * w + xx] = 1; } }
  for (let xx = 0; xx < w; xx++) { let run = -1e9; for (let yy = 0; yy < h; yy++) { if (tmp[yy * w + xx]) run = yy; near[yy * w + xx] = yy - run <= R ? 1 : 0; }
    run = 1e9; for (let yy = h - 1; yy >= 0; yy--) { if (tmp[yy * w + xx]) run = yy; if (run - yy <= R) near[yy * w + xx] = 1; } }
  let thick = 0, thin = 0; const out = wantImage ? x.createImageData(w, h) : null;
  for (let yy = 0; yy < h; yy++) for (let xx = 0; xx < w; xx++) {
    const i = yy * w + xx, g = rg[(yy + y0) * W + xx + x0], bg = g > 240;
    if (part[i] && bg) { thick++; if (out) { out.data[4 * i] = 255; out.data[4 * i + 1] = 120; out.data[4 * i + 3] = 230; } }
    else if (!part[i] && !bg && near[i]) { thin++; if (out) { out.data[4 * i + 1] = 190; out.data[4 * i + 3] = 230; } }
  }
  let img = null; if (out) { const oc = document.createElement("canvas"); oc.width = w; oc.height = h; oc.getContext("2d").putImageData(out, 0, 0); img = { c: oc, x0, y0 }; }
  return { thick, thin, img };
}
function layerRoi(L, pad = 30) {
  const im = loadImg(srcUrl(L)); if (!im.ok) return null; const M = layerM(L);
  const cs = [[0, 0], [im.width, 0], [0, im.height], [im.width, im.height]].map((p) => applyM(M, p));
  return [Math.min(...cs.map((p) => p[0])) - pad, Math.min(...cs.map((p) => p[1])) - pad, Math.max(...cs.map((p) => p[0])) + pad, Math.max(...cs.map((p) => p[1])) + pad];
}
function updateDiff(L) { if (!L.diff) { delete S.diff[L.id]; return; } const r = diffScore(L, layerM(L), layerRoi(L, 40), true); if (r) { S.diff[L.id] = r; L.diff_score = [r.thick, r.thin]; } }

async function refineByDiff(L, which) {
  // coordinate descent on the diff count (thick + thin); the pivot stays put when a pair is pinned
  const roi = layerRoi(L, 60); const f = (P) => { const r = diffScore(L, layerM(P), roi, false); return r ? r.thick + r.thin : Infinity; };
  const pinned = (L.pairs || []).some((p) => p.pin);
  const params = which === "scale" ? ["sx", "sy"] : ["sx", "sy", "rot", ...(pinned ? [] : ["tx", "ty"])];
  const P = { ...L, piv_ref: L.piv_ref.slice() };
  const get = (k) => k === "tx" ? P.piv_ref[0] : k === "ty" ? P.piv_ref[1] : P[k];
  const set = (k, v) => { if (k === "tx") P.piv_ref[0] = v; else if (k === "ty") P.piv_ref[1] = v; else P[k] = v; };
  const step = { sx: 0.01, sy: 0.01, rot: 0.5, tx: 4, ty: 4 };
  let best = f(P); const start = best; toast(`refining (start ${best})...`);
  for (let round = 0; round < 6; round++) {
    let improved = true;
    while (improved) {
      improved = false;
      for (const k of params) for (const sg of [1, -1]) {
        const old = get(k); set(k, old + sg * step[k]); const e = f(P);
        if (e < best) { best = e; improved = true; } else set(k, old);
      }
      await new Promise((r) => setTimeout(r, 0));
    }
    for (const k of params) step[k] /= 2;
  }
  L.sx = P.sx; L.sy = P.sy; L.rot = P.rot; L.piv_ref = P.piv_ref; L.fit = "manual";
  toast(`refined: ${start} -> ${best} px`); changed();
}

// ------------------------------------------------------------------ view transform
function vz() { return S.zoom[S.view] || fitZoom(); }
function fitZoom() {
  const v = S.views[S.view]; const W = cv.clientWidth, H = cv.clientHeight; if (!v || !v.size) return { s: 1, x: 0, y: 0 };
  const s = Math.min(W / v.size[0], H / v.size[1]) * 0.96; const z = { s, x: (W - v.size[0] * s) / 2, y: (H - v.size[1] * s) / 2 };
  S.zoom[S.view] = z; return z;
}
const toScr = (p) => { const z = vz(); return [p[0] * z.s + z.x, p[1] * z.s + z.y]; };
const toImg = (p) => { const z = vz(); return [(p[0] - z.x) / z.s, (p[1] - z.y) / z.s]; };

// ------------------------------------------------------------------ drawing
function draw() {
  const dpr = window.devicePixelRatio || 1, W = cv.clientWidth, H = cv.clientHeight;
  if (cv.width !== W * dpr || cv.height !== H * dpr) { cv.width = W * dpr; cv.height = H * dpr; }
  ctx.setTransform(1, 0, 0, 1, 0, 0); ctx.fillStyle = "#111"; ctx.fillRect(0, 0, cv.width, cv.height);
  const v = S.views[S.view]; if (!v) return;
  const z = vz(); const base = [dpr * z.s, 0, 0, dpr * z.s, dpr * z.x, dpr * z.y];
  ctx.setTransform(...base); ctx.imageSmoothingEnabled = z.s < 2;
  const opRef = +$("opRef").value, opE = +$("opEdges").value, opS = +$("opShade").value;
  ctx.fillStyle = "#fff"; ctx.fillRect(0, 0, v.size[0], v.size[1]);
  const ref = loadImg(refUrl(S.view)); if (ref.ok) { ctx.globalAlpha = opRef; ctx.drawImage(ref, 0, 0); }
  if (opS > 0 && v.shade_mtime) { const sh = loadImg(shadeUrl(S.view)); if (sh.ok) { ctx.globalAlpha = opS; ctx.drawImage(sh, 0, 0); } }
  for (const L of S.A.layers.filter((l) => l.view === S.view && l.visible !== false)) {
    const M = layerM(L);
    ctx.setTransform(...mulM(base, M)); ctx.globalAlpha = L.opacity ?? 0.55;
    const src = L.style === "photo" || L.style === "difference" ? loadImg(srcUrl(L)) : tinted(L);
    if (L.style === "difference") { ctx.globalAlpha = 1; ctx.globalCompositeOperation = "difference"; }
    if (src && (src.ok || src.getContext)) ctx.drawImage(src, 0, 0);
    ctx.globalCompositeOperation = "source-over";
    ctx.setTransform(...base);
    const df = S.diff[L.id]; if (L.diff && df && df.img) { ctx.globalAlpha = 1; ctx.drawImage(df.img.c, df.img.x0, df.img.y0); }
  }
  if (opE > 0 && v.cam) { const e = loadImg(edgesUrl(S.view)); if (e.ok) { ctx.globalAlpha = opE; ctx.drawImage(e, 0, 0); } }
  ctx.globalAlpha = 1; ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  drawVectors(v);
}
const mulM = (A, B) => [A[0] * B[0] + A[2] * B[1], A[1] * B[0] + A[3] * B[1], A[0] * B[2] + A[2] * B[3], A[1] * B[2] + A[3] * B[3], A[0] * B[4] + A[2] * B[5] + A[4], A[1] * B[4] + A[3] * B[5] + A[5]];

function mark(p, col, r = 4, shape = "o", lw = 1.5) {
  const [x, y] = toScr(p); ctx.strokeStyle = col; ctx.lineWidth = lw; ctx.beginPath();
  if (shape === "o") ctx.arc(x, y, r, 0, 7); else if (shape === "x") { ctx.moveTo(x - r, y - r); ctx.lineTo(x + r, y + r); ctx.moveTo(x - r, y + r); ctx.lineTo(x + r, y - r); }
  else if (shape === "+") { ctx.moveTo(x - r, y); ctx.lineTo(x + r, y); ctx.moveTo(x, y - r); ctx.lineTo(x, y + r); }
  else if (shape === "s") ctx.rect(x - r, y - r, 2 * r, 2 * r);
  ctx.stroke();
}
function label(p, txt, col, dx = 6, dy = -6) {
  if (!$("showLabels").checked) return; const [x, y] = toScr(p);
  ctx.font = "11px system-ui"; ctx.lineWidth = 3; ctx.strokeStyle = "#000a"; ctx.strokeText(txt, x + dx, y + dy); ctx.fillStyle = col; ctx.fillText(txt, x + dx, y + dy);
}
function line(a, b, col, lw = 1.5, dash = null) {
  const A = toScr(a), B = toScr(b); ctx.strokeStyle = col; ctx.lineWidth = lw; ctx.setLineDash(dash || []); ctx.beginPath(); ctx.moveTo(...A); ctx.lineTo(...B); ctx.stroke(); ctx.setLineDash([]);
}
function lineAcross(v, P0, d, col, lw, dash) {    // a 3D line drawn across the whole picture
  const a = project(v.cam, P0), b = project(v.cam, add3(P0, d)); const t = [b[0] - a[0], b[1] - a[1]], L = Math.hypot(...t);
  if (L < 1e-6) { mark(a, col, 5, "x", lw); return; }     // seen end-on
  const u = [t[0] / L, t[1] / L], ext = 4 * Math.max(...v.size);
  line([a[0] - u[0] * ext, a[1] - u[1] * ext], [a[0] + u[0] * ext, a[1] + u[1] * ext], col, lw, dash);
}
function hpInView(v, h) {
  const p = h.axis_of ? (S.hp[h.axis_of + " " + "R"] || h).p : h.p;
  return !(v.hide_zmin_below != null && p[2] < v.hide_zmin_below) && !(v.hide_zmax_above != null && p[2] > v.hide_zmax_above);
}
const isHL = (kind, id) => S.hl && S.hl.some((r) => r === kind + ":" + id);

function drawVectors(v) {
  const cam = v.cam;
  if (cam && $("showHP").checked) {
    const flt = $("hpFilter").value.trim().toLowerCase(), showL = $("showHPL").checked;
    for (const [n, h] of Object.entries(S.hp)) {
      const side = n.split(" ").pop(); if (side === "L" && !showL) continue;
      if (flt && !n.toLowerCase().includes(flt)) continue;
      if (!hpInView(v, h)) continue;                // the view's own sub-assembly cut (e.g. RV_p24: rear corner only)
      if (h.axis_of) { const ax = hpAxis(n); if (ax) lineAcross(v, ax.p0, ax.d, "#ffd24d88", 1, [6, 4]); continue; }
      const sel = S.sel && S.sel.kind === "hp" && S.sel.id === n, pp = hpProp(n);
      if (pp) {                                   // proposed: orange dot, the built position as a grey ghost
        const q0 = project(cam, h.p), q = project(cam, pp);
        mark(q0, "#9a9a9a", 3, "o", 1); line(q0, q, "#ff9f1c", 1);
        mark(q, sel ? "#fff" : "#ff9f1c", sel ? 5.5 : 4.5, "o", 2); label(q, n + " *", "#ff9f1c");
      } else { const q = project(cam, h.p); mark(q, sel ? "#fff" : "#ffd24d", sel ? 5 : 3.5, "o", sel ? 2 : 1.5); label(q, n, "#ffd24d"); }
    }
  }
  for (const ax of S.A.axes) {
    const act = ax.id === S.activeAxis, hl = isHL("axis", ax.id), col = hl ? "#ff5cf0" : act ? "#7df9ff" : "#39c6d6";
    if (cam && ax.d && ax.P0) lineAcross(v, ax.P0, ax.d, col, act || hl ? 1.6 : 1, [10, 5]);
    const o = ax.obs?.[S.view];
    if (o) { if (o[1]) line(o[0], o[1], col, 2.5); for (const p of o) mark(p, col, 4, "s"); label(o[o.length - 1], ax.label || ax.id, col); }
  }
  for (const pt of S.A.points) {
    const act = pt.id === S.activePoint, hl = isHL("point", pt.id), col = hl ? "#ff5cf0" : act ? "#9dff7a" : "#5ccf7a";
    const o = pt.obs?.[S.view], pc = cam ? ptCam(pt, S.view) : null, nm = (pt.label || pt.id) + (isMir(pt, S.view) ? " (mirrored)" : "");
    if (o) { mark(o, col, act ? 6 : 5, "o", 2); }
    if (cam && pt.P && pt.ray && !o) { lineAcross(v, pt.P, pt.ray, col, act || hl ? 1.6 : 1, [3, 4]); const q = project(pc, pt.P); label(q, nm + " (ray)", col); }
    else if (cam && pt.P) { const q = project(pc, pt.P); mark(q, col, 6, "+", 1.5); if (o) line(o, q, "#ff6b6b", 1); label(q, nm, col); }
    else if (o) label(o, pt.label || pt.id, col);
  }
  for (const L of S.A.layers.filter((l) => l.view === S.view)) {
    if (L.id !== S.activeLayer && !isHL("layer", L.id)) continue;
    const M = layerM(L);
    (L.pairs || []).forEach((p, i) => {
      const col = p.pin ? "#ff9f1c" : "#ffb347";
      if (p.img) { const q = applyM(M, p.img); mark(q, col, 4, "x", 2); }
      if (p.ref) { mark(p.ref, col, p.pin ? 7 : 5, "o", 2); label(p.ref, (p.pin ? "pin " : "") + (i + 1), col); }
      if (p.img && p.ref) line(applyM(M, p.img), p.ref, "#ff6b6b", 1);
    });
    mark(L.piv_ref, "#ff9f1c", 9, "+", 1);
  }
  for (const c of S.A.checks) {
    if (c.view !== S.view || !c.xy) continue; const hl = S.hl && S.hl.includes("check:" + c.id);
    mark(c.xy, hl ? "#ff5cf0" : "#c79bff", hl ? 10 : 7, "o", 2); label(c.xy, "check " + c.id, "#c79bff", 10, 4);
  }
  for (const u of (S.A.rulers || []).filter((r) => r.view === S.view)) {
    if (!u.a || !u.b) continue; const L = Math.hypot(u.b[0] - u.a[0], u.b[1] - u.a[1]);
    line(u.a, u.b, "#c45cff", 2); mark(u.a, "#c45cff", 4, "s", 2); mark(u.b, "#c45cff", 4, "s", 2);
    const m = [(u.a[0] + u.b[0]) / 2, (u.a[1] + u.b[1]) / 2];
    label(m, `${u.label ? u.label + " " : ""}real ${u.mm} mm${cam ? `, view reads ${(L / cam.k).toFixed(2)} mm` : ""} -> k ${(L / u.mm).toFixed(3)}${cam ? ` (${((L / u.mm / cam.k - 1) * 100).toFixed(1)}%)` : ""}`, "#c45cff", 8, -8);
  }
  if (cam) for (const [i, p] of (S.A.cam_pairs?.[S.view] || []).entries()) {
    if (!S.hp[p.hp] || !p.ref) continue; const q = project(cam, hpEff(p.hp));
    line(q, p.ref, "#ff4fa3", 1.5); mark(p.ref, "#ff4fa3", p.pin ? 7 : 5, "o", 2); mark(q, "#ff4fa3", 4, "x", 1.5);
    label(p.ref, (p.pin ? "pin " : "") + "cam " + (i + 1) + " " + p.hp, "#ff4fa3", 8, 12);
  }
  if (S.pending) {
    const p = S.pending; if (p.kind === "axis" && p.a) mark(p.a, "#7df9ff", 5, "s", 2);
    if (p.kind === "ruler" && p.a) mark(p.a, "#c45cff", 5, "s", 2);
    if (p.kind === "hppair" && cam && S.hp[p.hp]) mark(project(cam, hpEff(p.hp)), "#ff4fa3", 8, "o", 2.5);
    if (p.kind === "pair" && p.img) { const L = layerById(p.layer); if (L) mark(applyM(layerM(L), p.img), "#ff9f1c", 6, "x", 2.5); }
  }
}

// ------------------------------------------------------------------ hit testing + interaction
function handles() {                         // draggable things in this view: {p (img px), set(p), del(), kind, id}
  const out = [];
  for (const pt of S.A.points) { const o = pt.obs?.[S.view]; if (o) out.push({ p: o, kind: "point", id: pt.id, set: (q) => (pt.obs[S.view] = q), del: () => delete pt.obs[S.view] }); }
  for (const ax of S.A.axes) { const o = ax.obs?.[S.view]; if (o) o.forEach((p, i) => out.push({ p, kind: "axis", id: ax.id, set: (q) => (o[i] = q), del: () => delete ax.obs[S.view] })); }
  for (const L of S.A.layers.filter((l) => l.view === S.view && l.id === S.activeLayer)) {
    const M = layerM(L);
    (L.pairs || []).forEach((pr, i) => {
      if (pr.ref) out.push({ p: pr.ref, kind: "pairref", id: L.id, set: (q) => (pr.ref = q), del: () => L.pairs.splice(i, 1) });
      if (pr.img) out.push({ p: applyM(M, pr.img), kind: "pairimg", id: L.id, set: (q) => (pr.img = applyM(invM(layerM(L)), q)), del: () => L.pairs.splice(i, 1) });
    });
  }
  (S.A.rulers || []).forEach((u, i) => { if (u.view !== S.view) return;
    for (const e of ["a", "b"]) if (u[e]) out.push({ p: u[e], kind: "ruler", id: String(i), set: (q) => (u[e] = q), del: () => S.A.rulers.splice(i, 1) }); });
  (S.A.cam_pairs?.[S.view] || []).forEach((pr, i) => { if (pr.ref) out.push({ p: pr.ref, kind: "campair", id: String(i), set: (q) => (pr.ref = q), del: () => S.A.cam_pairs[S.view].splice(i, 1) }); });
  for (const c of S.A.checks) if (c.view === S.view && c.xy) out.push({ p: c.xy, kind: "check", id: c.id, set: (q) => (c.xy = q), del: () => { c.xy = null; } });
  return out;
}
function hit(scr) {
  let best = null, bd = 10;
  for (const h of handles()) { const q = toScr(h.p), d = Math.hypot(q[0] - scr[0], q[1] - scr[1]); if (d < bd) { bd = d; best = h; } }
  if (!best && $("showHP").checked && S.views[S.view].cam) {
    for (const [n, h] of Object.entries(S.hp)) {
      if (h.axis_of || !hpInView(S.views[S.view], h)) continue;
      if (n.endsWith(" L") && !$("showHPL").checked) continue;
      const flt = $("hpFilter").value.trim().toLowerCase(); if (flt && !n.toLowerCase().includes(flt)) continue;
      const pq = project(S.views[S.view].cam, hpEff(n)), q = toScr(pq), d = Math.hypot(q[0] - scr[0], q[1] - scr[1]);
      if (d < bd) { bd = d; best = { kind: "hp", id: n, p: pq,
        set: $("dragHP").checked ? (q2) => dragHardpoint(n, q2) : null,
        del: () => { delete S.A.proposed_hardpoints[hpSplit(n)[0]]; } }; }
    }
  }
  return best;
}
const evPos = (e) => { const r = cv.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; };
let spaceDown = false;
cv.addEventListener("contextmenu", (e) => e.preventDefault());
cv.addEventListener("wheel", (e) => {
  e.preventDefault(); const z = vz(), p = evPos(e), f = Math.exp(-e.deltaY * 0.0015);
  z.x = p[0] - (p[0] - z.x) * f; z.y = p[1] - (p[1] - z.y) * f; z.s *= f; draw();
}, { passive: false });
cv.addEventListener("dblclick", (e) => { if (e.button === 0 && S.mode === "select") { delete S.zoom[S.view]; draw(); } });
cv.addEventListener("mousedown", (e) => {
  const p = evPos(e);
  if (e.button === 1 || e.button === 2 || spaceDown) { const z = vz(); S.pan = { p, x: z.x, y: z.y }; return; }
  const ip = toImg(p);
  if (S.mode === "select") {
    const h = hit(p); S.sel = h ? { kind: h.kind, id: h.id } : null;
    if (h && h.set) { S.drag = h; S._dragFrom = p; }
    if (h) selectFromHit(h); renderPanels(); draw(); return;
  }
  if (S.mode === "point") {
    let pt = pointById(S.activePoint); if (!pt) { pt = newPoint(); }
    pt.obs = pt.obs || {}; pt.obs[S.view] = ip;
    pt.mirror = (pt.mirror || []).filter((x) => x !== S.view); if (e.shiftKey) pt.mirror.push(S.view);
    if (e.shiftKey) toast("mirrored observation: this view shows the other side of the car");
    changed(); return;
  }
  if (S.mode === "axis") {
    let ax = axisById(S.activeAxis); if (!ax) ax = newAxis();
    if (!S.pending || S.pending.kind !== "axis") { S.pending = { kind: "axis", a: ip }; hint("axis: second click along the axis"); draw(); }
    else { ax.obs = ax.obs || {}; ax.obs[S.view] = [S.pending.a, ip]; S.pending = null; hint(""); changed(); }
    return;
  }
  if (S.mode === "ruler") {
    if (!S.pending || S.pending.kind !== "ruler") { S.pending = { kind: "ruler", a: ip }; hint("ruler: click the other end"); draw(); return; }
    const a0 = S.pending.a; S.pending = null; hint("");
    const vc = S.views[S.view].cam, Lp = Math.hypot(ip[0] - a0[0], ip[1] - a0[1]), now = vc ? Lp / vc.k : null;
    const mm = parseFloat(prompt(`This view reads ${now ? now.toFixed(2) + " mm" : "?"} (${Lp.toFixed(1)} px at k ${vc ? vc.k.toFixed(3) : "?"}).
Real length, mm (in the view's plane):`, now ? now.toFixed(2) : "") || "");
    if (!(mm > 0)) { draw(); return; }
    const lab = prompt("what is it? (e.g. rear arm thickness)", "") || "";
    S.A.rulers = S.A.rulers || []; S.A.rulers.push({ id: uid("ru"), view: S.view, a: a0, b: ip, mm, label: lab });
    changed(); return;
  }
  if (S.mode === "hppair") {
    if (!S.views[S.view].cam) { toast("this view has no camera"); return; }
    if (!S.pending || S.pending.kind !== "hppair") {
      const h = hit(p); if (!h || h.kind !== "hp") { toast("click a hardpoint dot first"); return; }
      S.pending = { kind: "hppair", hp: h.id }; hint(`camera pair: now click where the manual draws ${h.id}`); draw(); return;
    }
    S.A.cam_pairs = S.A.cam_pairs || {}; (S.A.cam_pairs[S.view] = S.A.cam_pairs[S.view] || []).push({ hp: S.pending.hp, ref: ip, pin: false });
    S.pending = null; hint(""); const n = S.A.cam_pairs[S.view].length;
    toast(fitCamPairs(S.view, S.keepRot !== false) ? proposeCamFromPairs(S.view, S.keepRot !== false) : "1 pair: add another to fit the camera"); changed(); return;
  }
  if (S.mode === "pair") {
    const L = layerById(S.activeLayer);
    if (!L || L.view !== S.view) { toast("select a photo layer of this view first"); return; }
    if (!S.pending || S.pending.kind !== "pair") { S.pending = { kind: "pair", layer: L.id, img: applyM(invM(layerM(L)), ip) }; hint("pair: now click where that feature is on the manual"); draw(); }
    else { L.pairs = L.pairs || []; L.pairs.push({ img: S.pending.img, ref: ip, pin: false }); S.pending = null; hint("");
      const r = fitLayer(L); toast(r); changed(); }
  }
});
window.addEventListener("mousemove", (e) => {
  const p = evPos(e);
  if (S.pan) { const z = vz(); z.x = S.pan.x + p[0] - S.pan.p[0]; z.y = S.pan.y + p[1] - S.pan.p[1]; draw(); return; }
  if (S.drag) {
    if (!S._dragMoved && Math.hypot(p[0] - S._dragFrom[0], p[1] - S._dragFrom[1]) < 3) return;
    S.drag.set(toImg(p)); S._dragMoved = true; recompute(false); draw(); return;
  }
  if (e.target === cv) status(toImg(p));
});
window.addEventListener("mouseup", () => {
  if (S.pan) S.pan = null;
  if (S.drag) { const d = S.drag; S.drag = null; if (S._dragMoved) { S._dragMoved = false; if (d.kind.startsWith("pair")) { const L = layerById(d.id); if (L && L.fit !== "manual") toast(fitLayer(L)); }
      if (d.kind === "campair" && fitCamPairs(S.view, S.keepRot !== false)) toast(proposeCamFromPairs(S.view, S.keepRot !== false)); changed(); } }
});
window.addEventListener("keydown", (e) => {
  if (e.target.tagName === "INPUT" || e.target.tagName === "TEXTAREA" || e.target.tagName === "SELECT") return;
  if (e.key === " ") { spaceDown = true; e.preventDefault(); return; }
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "s") { e.preventDefault(); save(); return; }
  const k = e.key.toLowerCase();
  if (k === "v") setMode("select"); else if (k === "p") setMode("point"); else if (k === "a") setMode("axis"); else if (k === "f") setMode("pair"); else if (k === "g") setMode("hppair"); else if (k === "r") setMode("ruler");
  else if (k === "escape") { S.pending = null; hint(""); draw(); }
  else if (k === "h") { $("showHP").checked = !$("showHP").checked; draw(); }
  else if (k === "e") { $("opEdges").value = +$("opEdges").value > 0 ? 0 : 0.8; draw(); }
  else if (k === "m") { $("opRef").value = +$("opRef").value > 0 ? 0 : 1; draw(); }
  else if (k === "d") { const L = layerById(S.activeLayer); if (L) { L.diff = !L.diff; updateDiff(L); renderPanels(); draw(); } }
  else if (e.key === "Delete" || e.key === "Backspace") { const h = S.drag || (S.sel && (S.sel.kind === "hp" ? { del: () => { delete S.A.proposed_hardpoints[hpSplit(S.sel.id)[0]]; } } : handles().find((x) => x.kind === S.sel.kind && x.id === S.sel.id))); if (h && h.del) { h.del(); S.sel = null; changed(); } }
  else if (/^[1-9]$/.test(e.key)) { const vs = Object.keys(S.views); if (vs[+e.key - 1]) setView(vs[+e.key - 1]); }
});
window.addEventListener("keyup", (e) => { if (e.key === " ") spaceDown = false; });
window.addEventListener("resize", draw);
function selectFromHit(h) {
  if (h.kind === "point") S.activePoint = h.id; if (h.kind === "axis") S.activeAxis = h.id;
  if (h.kind === "pairref" || h.kind === "pairimg") S.activeLayer = h.id;
}
function setMode(m) { S.mode = m; S.pending = null; hint(""); document.querySelectorAll("[data-mode]").forEach((b) => b.classList.toggle("on", b.dataset.mode === m)); draw(); }
document.querySelectorAll("[data-mode]").forEach((b) => (b.onclick = () => setMode(b.dataset.mode)));
function setView(vn) { S.view = vn; S.pending = null; renderPanels(); draw(); localStorage.setItem("align.view", vn); }

function status(ip) {
  const v = S.views[S.view]; $("stPx").textContent = `px ${ip[0].toFixed(1)}, ${ip[1].toFixed(1)}`;
  if (v.cam) { const a = (ip[0] - v.cam.c[0]) / v.cam.k, b = (v.cam.c[1] - ip[1]) / v.cam.k;
    const ax = ["x", "y", "z"], R = v.cam.R, nm = (r) => { const i = r.findIndex((c) => Math.abs(c) > 0.999); return i >= 0 ? (r[i] > 0 ? "" : "-") + ax[i] : "rt"; };
    $("stMm").textContent = `view mm: ${nm(R[0])} ${a.toFixed(2)}, ${nm(R[1]).replace("rt", "up")} ${b.toFixed(2)}`; }
  else $("stMm").textContent = "view not fitted (no camera)";
}
function hint(t) { $("stHint").textContent = t; }
let toastT = 0; function toast(t) { const e = $("toast"); e.textContent = t; e.style.display = "block"; clearTimeout(toastT); toastT = setTimeout(() => (e.style.display = "none"), 3000); }

// ------------------------------------------------------------------ model
const pointById = (id) => S.A.points.find((p) => p.id === id);
const axisById = (id) => S.A.axes.find((p) => p.id === id);
const layerById = (id) => S.A.layers.find((p) => p.id === id);
function newPoint() { const pt = { id: uid("pt"), label: "point " + (S.A.points.length + 1), hardpoint: "", obs: {}, note: "" }; S.A.points.push(pt); S.activePoint = pt.id; return pt; }
function newAxis() { const ax = { id: uid("ax"), label: "axis " + (S.A.axes.length + 1), hardpoint: "", obs: {}, note: "" }; S.A.axes.push(ax); S.activeAxis = ax.id; return ax; }
function recompute(panels = true) {
  for (const p of S.A.points) solvePoint(p);
  for (const a of S.A.axes) solveAxis(a);
  if (panels) renderPanels();
}
let saveT = 0;
function changed() { S.dirty = true; applyCamPreview(); recompute(); for (const L of S.A.layers) if (L.diff && L.view === S.view) updateDiff(L); draw(); $("saveState").textContent = "unsaved"; clearTimeout(saveT); saveT = setTimeout(save, 1000); }

function serial() {           // what goes into alignment.json: data only, solved results rounded
  const r = (a, n = 4) => a == null ? a : a.map((c) => +c.toFixed(n));
  const A = JSON.parse(JSON.stringify(S.A));
  for (const p of A.points) { p.P = r(p.P); if (p.res) for (const k in p.res) p.res[k] = +p.res[k].toFixed(3); }
  for (const a of A.axes) { a.P0 = r(a.P0); a.d = r(a.d, 6); if (a.res) for (const k in a.res) a.res[k] = { deg: +a.res[k].deg.toFixed(3), mm: +a.res[k].mm.toFixed(3) }; }
  for (const L of A.layers) { L.M = r(layerM(L), 6); L.pair_res_mm = pairResiduals(L).map((x) => x == null ? null : +x.toFixed(3)); }
  return A;
}
async function save() {
  if (S.saving || !S.dirty) return; S.saving = true; clearTimeout(saveT);
  try {
    const res = await fetch("/api/alignment", { method: "POST", body: JSON.stringify(serial()) });
    const j = await res.json();
    if (res.status === 409) { $("saveState").innerHTML = `<span class="bad">conflict: the file changed on disk (rev ${j.rev}).</span> <button id="ovr">overwrite</button> <button id="rld">discard mine</button>`;
      $("ovr").onclick = () => { S.A.rev = j.rev; S.saving = false; save(); }; $("rld").onclick = () => load(true); return; }
    S.A.rev = j.rev; S.dirty = false; $("saveState").textContent = "saved rev " + j.rev;
  } catch (err) { $("saveState").textContent = "save failed: " + err; } finally { S.saving = false; }
}
async function load(alignmentToo = true) {
  const st = await (await fetch("/api/state")).json();
  const keepGray = {}; for (const [n, v] of Object.entries(S.views)) if (v._gray) keepGray[n] = v._gray;
  S.views = st.views; for (const v of Object.values(S.views)) v.cam0 = v.cam; for (const n in keepGray) if (S.views[n]) S.views[n]._gray = keepGray[n];
  S.hp = st.hardpoints; S.photos = st.photos;
  if (S.geomMtime !== st.geom_mtime) { S.geomMtime = st.geom_mtime; }
  if (alignmentToo || !S.A) { S.A = st.alignment; S.dirty = false; $("saveState").textContent = "rev " + S.A.rev; S.tint = {}; S.diff = {}; }
  for (const L of S.A.layers) { L.thr ??= 200; L.sx ??= 1; L.sy ??= 1; L.rot ??= 0; L.sh ??= 0; L.piv_img ??= [0, 0]; L.piv_ref ??= [0, 0]; L.fit ??= "scale_xy"; }
  if (!S.view || !S.views[S.view]) S.view = localStorage.getItem("align.view") in S.views ? localStorage.getItem("align.view") : Object.keys(S.views)[0];
  applyCamPreview(); recompute(); for (const L of S.A.layers) if (L.diff) updateDiff(L); renderViews(); draw();
}
setInterval(async () => {                    // pick up Claude's edits (and a new model export)
  try {
    const r = await (await fetch("/api/rev")).json();
    if (r.geom_mtime !== S.geomMtime) { toast("model re-exported: overlays updated"); await load(false); }
    if (r.rev !== S.A.rev && !S.dirty && !S.saving) { await load(true); toast("alignment.json updated (rev " + r.rev + ")"); }
    else if (r.rev !== S.A.rev && S.dirty) $("saveState").innerHTML = `<span class="warn">file changed on disk (rev ${r.rev}) while you have unsaved edits</span>`;
  } catch (e) {}
}, 2000);

// ------------------------------------------------------------------ panels
const esc = (s) => String(s ?? "").replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
const f2 = (x, n = 2) => x == null ? "-" : (+x).toFixed(n);
function renderViews() {
  const el = $("views"); el.innerHTML = "";
  Object.keys(S.views).forEach((vn, i) => {
    const b = document.createElement("button"); b.textContent = (i < 9 ? i + 1 + " " : "") + vn; b.title = S.views[vn].step || "";
    if (!S.views[vn].cam) b.style.opacity = 0.6; b.className = vn === S.view ? "on" : ""; b.onclick = () => setView(vn); el.appendChild(b);
  });
}
function hpOptions(sel, axes) {
  const names = Object.keys(S.hp).filter((n) => !!S.hp[n].axis_of === axes).sort();
  return `<option value="">(none)</option>` + names.map((n) => `<option ${n === sel ? "selected" : ""}>${esc(n)}</option>`).join("");
}
function renderPanels() {
  renderViews(); $("stView").textContent = S.view + (S.views[S.view]?.step ? " - " + S.views[S.view].step : "");
  // layers
  const ll = $("layers"); ll.innerHTML = "";
  for (const L of S.A.layers.filter((l) => l.view === S.view)) {
    const d = document.createElement("div"); d.className = "item" + (L.id === S.activeLayer ? " sel" : "");
    const res = pairResiduals(L);
    d.innerHTML = `<div class="hd"><input type="checkbox" data-k="visible" ${L.visible !== false ? "checked" : ""}><b>${esc(L.label || srcName(L))}</b><span class="dim">${esc(srcName(L))}</span></div>
      ${L.id === S.activeLayer ? `
      <div class="row">show <select data-k="style"><option value="tint" ${L.style !== "photo" ? "selected" : ""}>part (tinted)</option><option value="photo" ${L.style === "photo" ? "selected" : ""}>image</option><option value="difference" ${L.style === "difference" ? "selected" : ""}>difference</option></select>
        <input type="range" min="0" max="1" step="0.05" value="${L.opacity ?? 0.55}" data-k="opacity" data-num> thr <input type="number" value="${L.thr}" data-k="thr" data-num style="width:50px"></div>
      <div class="row">fit <select data-k="fit">${["similarity", "scale_xy", "affine", "manual"].map((f) => `<option ${f === L.fit ? "selected" : ""}>${f}</option>`).join("")}</select>
        <button data-act="fit">fit pairs</button></div>
      <table class="kv">
        <tr><td>rotation deg</td><td><input type="number" step="0.05" value="${f2(L.rot, 3)}" data-k="rot" data-num></td></tr>
        <tr><td>scale photo x</td><td><input type="number" step="0.001" value="${f2(L.sx, 5)}" data-k="sx" data-num> <span class="dim">${S.views[S.view].cam ? f2(L.sx / S.views[S.view].cam.k, 5) + " mm/px" : ""}</span></td></tr>
        <tr><td>scale photo y</td><td><input type="number" step="0.001" value="${f2(L.sy, 5)}" data-k="sy" data-num> <span class="dim">${S.views[S.view].cam ? f2(L.sy / S.views[S.view].cam.k, 5) + " mm/px" : ""}</span></td></tr>
        <tr><td>shear</td><td><input type="number" step="0.001" value="${f2(L.sh, 5)}" data-k="sh" data-num></td></tr>
        <tr><td>pivot photo px</td><td>${f2(L.piv_img[0], 1)}, ${f2(L.piv_img[1], 1)}</td></tr>
        <tr><td>pivot manual px</td><td>${f2(L.piv_ref[0], 1)}, ${f2(L.piv_ref[1], 1)}</td></tr>
      </table>
      <div class="row"><b>pairs</b> <span class="dim">(F, then click photo feature, then manual)</span></div>
      ${(L.pairs || []).map((p, i) => `<div class="row"><span>${i + 1}</span><label><input type="checkbox" data-pin="${i}" ${p.pin ? "checked" : ""}> pin</label>
        <span class="${res[i] > 0.2 ? "warn" : "dim"}">${res[i] == null ? "" : f2(res[i], 3) + " mm"}</span><input data-pnote="${i}" value="${esc(p.note || "")}" placeholder="what" style="width:110px"><button data-pdel="${i}">x</button></div>`).join("")}
      <div class="row"><label><input type="checkbox" data-k="diff" ${L.diff ? "checked" : ""}> diff (D)</label>
        <span>${L.diff && L.diff_score ? `<span style="color:#ff7a00">${L.diff_score[0]}</span> / <span class="ok">${L.diff_score[1]}</span> px` : ""}</span></div>
      <div class="row"><button data-act="refs">refine scale by diff</button><button data-act="refa">refine all by diff</button></div>
      ${L.source_view ? `<div class="row"><b>cameras</b> <button data-act="fromcams" title="place the layer where the two fitted cameras say it is">reset from cameras</button></div>
      <div class="row"><label><input type="checkbox" id="keepRot" ${S.keepRot !== false ? "checked" : ""}> keep camera rotation (exact CAD views)</label></div>
      <div class="row"><button data-act="cam_src">propose ${esc(L.source_view)} camera</button><button data-act="cam_dst">propose ${esc(L.view)} camera</button></div>
      <div class="dim">proposes the camera that makes the cameras agree with this layer's fit, the other view staying as it is</div>` : ""}
      <div class="row"><input data-k="label" value="${esc(L.label || "")}" placeholder="label"><button data-act="del" class="bad">delete layer</button></div>
      <textarea data-k="note" placeholder="notes">${esc(L.note || "")}</textarea>` : ""}`;
    d.querySelector(".hd").onclick = (e) => { if (e.target.tagName !== "INPUT") { S.activeLayer = S.activeLayer === L.id ? null : L.id; renderPanels(); draw(); } };
    d.querySelectorAll("[data-k]").forEach((inp) => {
      inp.onchange = inp.oninput = () => {
        const k = inp.dataset.k; let val = inp.type === "checkbox" ? inp.checked : inp.dataset.num !== undefined ? +inp.value : inp.value;
        L[k] = val; if (["rot", "sx", "sy", "sh"].includes(k)) L.fit = "manual";
        if (k === "thr") S.tint = {};
        if (k === "diff" || k === "thr") updateDiff(L);
        if (inp.type === "range") { draw(); scheduleSaveOnly(); return; }
        if (inp.tagName === "TEXTAREA" || (inp.tagName === "INPUT" && inp.type === "text") || k === "label") { scheduleSaveOnly(); return; }
        if (k === "fit" && val !== "manual") toast(fitLayer(L));
        changed();
      };
    });
    d.querySelectorAll("[data-pin]").forEach((c) => (c.onchange = () => { L.pairs.forEach((p, i) => (p.pin = i === +c.dataset.pin ? c.checked : false)); toast(fitLayer(L)); changed(); }));
    d.querySelectorAll("[data-pdel]").forEach((b) => (b.onclick = () => { L.pairs.splice(+b.dataset.pdel, 1); toast(fitLayer(L)); changed(); }));
    d.querySelectorAll("[data-pnote]").forEach((b) => (b.onchange = () => { L.pairs[+b.dataset.pnote].note = b.value; scheduleSaveOnly(); }));
    d.querySelectorAll("[data-act]").forEach((b) => (b.onclick = () => {
      const a = b.dataset.act;
      if (a === "fit") { toast(fitLayer(L)); changed(); }
      if (a === "refs") refineByDiff(L, "scale"); if (a === "refa") refineByDiff(L, "all");
      if (a === "fromcams") { const r = placeFromCams(L); toast(r); changed(); }
      if (a === "cam_src" || a === "cam_dst") {
        const keep = $("keepRot").checked; S.keepRot = keep;
        const r = a === "cam_src" ? proposeCam(L.source_view, L.view, layerM(L), keep, L) : proposeCam(L.view, L.source_view, invM(layerM(L)), keep, L);
        toast(r); changed();
      }
      if (a === "del" && confirm("delete layer " + (L.label || L.image) + "?")) { S.A.layers.splice(S.A.layers.indexOf(L), 1); changed(); }
    }));
    ll.appendChild(d);
  }
  // points
  const pl = $("points"); pl.innerHTML = "";
  for (const pt of S.A.points) {
    const d = document.createElement("div"), act = pt.id === S.activePoint; d.className = "item" + (act ? " sel" : "");
    const hp = pt.hardpoint ? hpPoint(pt.hardpoint) : null, dl = hp && pt.P ? sub3(pt.P, hp) : null;
    d.innerHTML = `<div class="hd"><b>${esc(pt.label || pt.id)}</b><span class="dim">${Object.keys(pt.obs || {}).length} view(s)</span></div>
      ${act ? `<div class="row"><input data-k="label" value="${esc(pt.label || "")}" style="width:140px"> hardpoint <select data-k="hardpoint">${hpOptions(pt.hardpoint, false)}</select></div>
      <table class="kv"><tr><td>3D (mm)</td><td>${pt.P ? pt.P.map((c) => f2(c)).join(", ") : "-"}</td></tr>
      <tr><td></td><td class="dim">${esc(pt.info || "")}</td></tr>
      ${hp ? `<tr><td>hardpoint</td><td>${hp.map((c) => f2(c)).join(", ")}</td></tr><tr><td>point - hp</td><td class="${dl && norm3(dl) > 0.3 ? "warn" : "ok"}">${dl ? dl.map((c) => f2(c)).join(", ") + " (" + f2(norm3(dl)) + ")" : "-"}</td></tr>` : ""}
      ${Object.entries(pt.res || {}).map(([vn, r]) => `<tr><td>${esc(vn)}</td><td class="${r > 0.2 ? "warn" : "dim"}">residual ${f2(r, 3)} mm
        <label title="this view shows the other side of the car (mirrored)"><input type="checkbox" data-mir="${esc(vn)}" ${isMir(pt, vn) ? "checked" : ""}> mirrored</label> <button data-odel="${esc(vn)}">x</button></td></tr>`).join("")}
      </table>
      <textarea data-k="note" placeholder="notes">${esc(pt.note || "")}</textarea>
      <div class="row">${pt.hardpoint && pt.P ? `<button data-act="propose">propose as ${esc(pt.hardpoint)}</button>` : ""}<button data-act="del" class="bad">delete</button></div>` : ""}`;
    d.querySelector(".hd").onclick = () => { S.activePoint = act ? null : pt.id; if (!act) setMode("point"); renderPanels(); draw(); };
    wireFeature(d, pt, S.A.points);
    pl.appendChild(d);
  }
  // axes
  const al = $("axes"); al.innerHTML = "";
  for (const ax of S.A.axes) {
    const d = document.createElement("div"), act = ax.id === S.activeAxis; d.className = "item" + (act ? " sel" : "");
    const hpa = ax.hardpoint ? hpAxis(ax.hardpoint) : null;
    let cmp = "";
    if (hpa && ax.d) { const ang = Math.acos(Math.min(1, Math.abs(dot(ax.d, hpa.d)))) * 180 / Math.PI; const w = sub3(hpa.p0, ax.P0), off = norm3(sub3(w, mul3(ax.d, dot(w, ax.d))));
      cmp = `<tr><td>vs hardpoint</td><td class="${ang > 0.3 || off > 0.3 ? "warn" : "ok"}">${f2(ang, 3)} deg, base ${f2(off)} mm off the line</td></tr>`; }
    d.innerHTML = `<div class="hd"><b>${esc(ax.label || ax.id)}</b><span class="dim">${Object.keys(ax.obs || {}).length} view(s)</span></div>
      ${act ? `<div class="row"><input data-k="label" value="${esc(ax.label || "")}" style="width:140px"> hardpoint <select data-k="hardpoint">${hpOptions(ax.hardpoint, true)}</select></div>
      <table class="kv"><tr><td>point (mm)</td><td>${ax.P0 ? ax.P0.map((c) => f2(c)).join(", ") : "-"}</td></tr>
      <tr><td>direction</td><td>${ax.d ? ax.d.map((c) => f2(c, 5)).join(", ") : "-"}</td></tr>
      <tr><td></td><td class="dim">${esc(ax.info || "")}</td></tr>${cmp}
      ${Object.entries(ax.res || {}).map(([vn, r]) => `<tr><td>${esc(vn)}</td><td class="${Math.abs(r.deg) > 0.3 || r.mm > 0.2 ? "warn" : "dim"}">${f2(r.deg, 3)} deg, ${f2(r.mm, 3)} mm <button data-odel="${esc(vn)}">x</button></td></tr>`).join("")}
      </table><textarea data-k="note" placeholder="notes">${esc(ax.note || "")}</textarea>
      <div class="row">${ax.hardpoint && ax.d ? `<button data-act="propose">propose as ${esc(ax.hardpoint)}</button>` : ""}<button data-act="del" class="bad">delete</button></div>` : ""}`;
    d.querySelector(".hd").onclick = () => { S.activeAxis = act ? null : ax.id; if (!act) setMode("axis"); renderPanels(); draw(); };
    wireFeature(d, ax, S.A.axes);
    al.appendChild(d);
  }
  // proposed hardpoints
  const pp = $("proposed"); const pr = S.A.proposed_hardpoints || {};
  const selHp = S.sel && S.sel.kind === "hp" ? S.sel.id : null;
  pp.innerHTML = (selHp ? `<div class="item sel"><b>${esc(selHp)}</b> <span class="dim">selected</span><br>built ${hpPoint(selHp).map((c) => f2(c, 2)).join(", ")}
      ${hpProp(selHp) ? `<br>proposed ${hpProp(selHp).map((c) => f2(c, 2)).join(", ")}` : `<br><span class="dim">drag it in a view to propose a move (Del removes the proposal)</span>`}</div>` : "")
    + (Object.keys(pr).length ? Object.entries(pr).map(([k, v]) => {
      const dl = v.p && v.orig ? sub3(v.p, v.orig) : null;
      return `<div class="item"><b>${esc(k)}</b> <span class="dim">${esc(v.from || "")}</span><br>${(v.p || v.d || []).map((c) => f2(c, 3)).join(", ")}
      ${dl ? `<br><span class="warn">moved ${dl.map((c) => f2(c, 2)).join(", ")} (${f2(norm3(dl), 2)} mm)</span>` : ""}
      <textarea data-prnote="${esc(k)}" placeholder="why">${esc(v.note || "")}</textarea><button data-prdel="${esc(k)}">x</button></div>`; }).join("")
    : `<span class="dim">none yet: drag a hardpoint in a view, or "propose" on a point or axis linked to one. Claude applies them to the kit setup only after you approve (test build first).</span>`);
  pp.querySelectorAll("[data-prnote]").forEach((b) => (b.onchange = () => { S.A.proposed_hardpoints[b.dataset.prnote].note = b.value; scheduleSaveOnly(); }));
  pp.querySelectorAll("[data-prdel]").forEach((b) => (b.onclick = () => { delete S.A.proposed_hardpoints[b.dataset.prdel]; changed(); }));
  renderCamera();
  renderChecks();
}
function renderCamera() {
  const el = $("camera"), v = S.views[S.view]; if (!v) return;
  if (!v.cam0) { el.innerHTML = `<span class="dim">no fitted camera</span>`; return; }
  const pc = S.A.proposed_cams?.[S.view];
  el.innerHTML = `<table class="kv"><tr><td>k px/mm</td><td>${f2(v.cam0.k, 5)}</td></tr><tr><td>c px</td><td>${f2(v.cam0.c[0], 2)}, ${f2(v.cam0.c[1], 2)}</td></tr>
    ${v.rot_locked ? `<tr><td></td><td class="dim">rotation locked (exact CAD view)</td></tr>` : ""}</table>
    ${pc ? `<div class="item"><b>proposed</b> <span class="dim">${esc(pc.from || "")}</span>
      <div class="row">scale <input type="number" step="0.01" value="${pc.scale_pct}" data-c="scale_pct" style="width:70px">%</div>
      <div class="row">shift <input type="number" step="0.5" value="${pc.shift_px[0]}" data-c="sx" style="width:60px"> <input type="number" step="0.5" value="${pc.shift_px[1]}" data-c="sy" style="width:60px"> px</div>
      <div class="row">roll <input type="number" step="0.01" value="${pc.roll_deg}" data-c="roll" style="width:70px"> deg <span class="dim">fit leaves ${pc.fit_res_px} px</span></div>
      <div class="row"><span class="tag st-${pc.status === "proposed" ? "open" : "ok"}">${esc(pc.status)}</span><button data-c="drop" class="bad">drop</button></div>
      <div class="dim">Claude writes it into views.json once you say so (a view fix: the scores move without the model changing).</div></div>`
      : `<div class="row"><button data-c="new">propose an edit by hand</button></div>`}
    <div class="row"><b>rulers</b> <span class="dim">(R: two clicks + the real length; they set the scale)</span></div>
    ${(S.A.rulers || []).map((u, i) => u.view !== S.view ? "" : (() => { const L = Math.hypot(u.b[0] - u.a[0], u.b[1] - u.a[1]); return `<div class="row"><span style="flex:1">${esc(u.label || "ruler")}</span>
      <input type="number" step="0.1" value="${u.mm}" data-rmm="${i}" style="width:55px"> mm <span class="dim">reads ${(L / v.cam.k).toFixed(2)} mm, k ${(L / u.mm).toFixed(3)} (${((L / u.mm / v.cam.k - 1) * 100).toFixed(1)}%)</span><button data-rdel="${i}">x</button></div>`; })()).join("")}
    <div class="row"><b>hardpoint pairs</b> <span class="dim">(G: click a hardpoint, then the manual)</span></div>
    <div class="row"><label><input type="checkbox" id="camKeepRot" ${S.keepRot !== false ? "checked" : ""}> keep rotation</label>
      <label><input type="checkbox" id="camUsePts" ${S.usePts !== false ? "checked" : ""}> + points from other views</label>
      <button data-c="fitpairs">fit camera</button></div>
    ${(() => { const ob = camObs(S.view, true).filter((o) => o.src.startsWith("point")); return ob.length ? `<div class="dim">shared points: ${ob.map((o) => esc(o.src)).join("; ")}</div>` : `<div class="dim">no shared points: place a point (P) in this view and in another one</div>`; })()}
    ${(S.A.cam_pairs?.[S.view] || []).map((pr, i) => { const q = S.hp[pr.hp] && pr.ref ? project(v.cam, hpEff(pr.hp)) : null; const r = q ? Math.hypot(q[0] - pr.ref[0], q[1] - pr.ref[1]) / v.cam.k : null;
      return `<div class="row"><span>${i + 1}</span><span style="flex:1;overflow:hidden;text-overflow:ellipsis">${esc(pr.hp)}</span><label><input type="checkbox" data-cpin="${i}" ${pr.pin ? "checked" : ""}> pin</label>
        <span class="${r > 0.2 ? "warn" : "dim"}">${r == null ? "" : f2(r, 2) + " mm"}</span><button data-cdel="${i}">x</button></div>`; }).join("")}`;
  el.querySelectorAll("input[data-c]").forEach((inp) => (inp.onchange = () => {
    const p = S.A.proposed_cams[S.view], c0 = v.cam0;
    if (inp.dataset.c === "scale_pct") p.scale_pct = +inp.value; if (inp.dataset.c === "sx") p.shift_px[0] = +inp.value;
    if (inp.dataset.c === "sy") p.shift_px[1] = +inp.value; if (inp.dataset.c === "roll") p.roll_deg = +inp.value;
    const th = p.roll_deg * Math.PI / 180, c = Math.cos(th), s = Math.sin(th), [rt, up, fw] = c0.R;
    p.cam = { R: [add3(mul3(rt, c), mul3(up, s)), add3(mul3(rt, -s), mul3(up, c)), fw.slice()], k: c0.k * (1 + p.scale_pct / 100), c: [c0.c[0] + p.shift_px[0], c0.c[1] + p.shift_px[1]] };
    p.from = (p.from || "") .replace(/ \(edited\)$/, "") + " (edited)"; changed();
  }));
  const b = el.querySelector("[data-c=drop]"); if (b) b.onclick = () => { delete S.A.proposed_cams[S.view]; changed(); };
  const kr = $("camKeepRot"); if (kr) kr.onchange = () => { S.keepRot = kr.checked; };
  const up = $("camUsePts"); if (up) up.onchange = () => { S.usePts = up.checked; };
  const fp = el.querySelector("[data-c=fitpairs]"); if (fp) fp.onclick = () => { toast(proposeCamFromPairs(S.view, $("camKeepRot").checked)); changed(); };
  el.querySelectorAll("[data-cpin]").forEach((c) => (c.onchange = () => { S.A.cam_pairs[S.view].forEach((p, i) => (p.pin = i === +c.dataset.cpin ? c.checked : false));
    if (fitCamPairs(S.view, $("camKeepRot").checked)) toast(proposeCamFromPairs(S.view, $("camKeepRot").checked)); changed(); }));
  el.querySelectorAll("[data-cdel]").forEach((c) => (c.onclick = () => { S.A.cam_pairs[S.view].splice(+c.dataset.cdel, 1); changed(); }));
  el.querySelectorAll("[data-rmm]").forEach((c) => (c.onchange = () => { S.A.rulers[+c.dataset.rmm].mm = +c.value; changed(); }));
  el.querySelectorAll("[data-rdel]").forEach((c) => (c.onclick = () => { S.A.rulers.splice(+c.dataset.rdel, 1); changed(); }));
  const n = el.querySelector("[data-c=new]"); if (n) n.onclick = () => {
    S.A.proposed_cams = S.A.proposed_cams || {};
    S.A.proposed_cams[S.view] = { cam: JSON.parse(JSON.stringify(v.cam0)), old: { k: v.cam0.k, c: v.cam0.c }, roll_deg: 0, scale_pct: 0, shift_px: [0, 0], fit_res_px: 0, from: "by hand", status: "proposed" };
    changed();
  };
}
function wireFeature(d, f, list) {
  d.querySelectorAll("[data-k]").forEach((inp) => (inp.onchange = () => { f[inp.dataset.k] = inp.value; if (inp.dataset.k === "hardpoint") changed(); else scheduleSaveOnly(); }));
  d.querySelectorAll("[data-odel]").forEach((b) => (b.onclick = () => { delete f.obs[b.dataset.odel]; changed(); }));
  d.querySelectorAll("[data-mir]").forEach((c) => (c.onchange = () => { const vn = c.dataset.mir; f.mirror = (f.mirror || []).filter((x) => x !== vn); if (c.checked) f.mirror.push(vn); changed(); }));
  d.querySelectorAll("[data-act]").forEach((b) => (b.onclick = () => {
    if (b.dataset.act === "del" && confirm("delete " + (f.label || f.id) + "?")) { list.splice(list.indexOf(f), 1); changed(); }
    if (b.dataset.act === "propose") {
      // setup values are the right side: mirror x for a left-side hardpoint
      const side = f.hardpoint.split(" ").pop(), key = f.hardpoint.replace(/ [RL]$/, ""), mir = (v) => side === "L" ? [-v[0], v[1], v[2]] : v;
      S.A.proposed_hardpoints = S.A.proposed_hardpoints || {};
      if (f.P) S.A.proposed_hardpoints[key] = { p: mir(f.P).map((c) => +c.toFixed(4)), from: `point "${f.label}" (${Object.keys(f.obs).join(", ")})`, status: "proposed" };
      else S.A.proposed_hardpoints[key] = { d: mir(f.d).map((c) => +c.toFixed(6)), p0: mir(f.P0).map((c) => +c.toFixed(4)), from: `axis "${f.label}" (${Object.keys(f.obs).join(", ")})`, status: "proposed" };
      changed();
    }
  }));
}
function renderChecks() {
  const el = $("checks"); el.innerHTML = "";
  const order = { open: 0, comment: 1, changed: 2, ok: 3 };
  const list = S.A.checks.slice().sort((a, b) => (order[a.status] ?? 0) - (order[b.status] ?? 0));
  if (!list.length) el.innerHTML = `<span class="dim">no checks yet</span>`;
  for (const c of list) {
    const d = document.createElement("div"); d.className = "item" + (S.hl && S.hl.includes("check:" + c.id) ? " sel" : "");
    d.innerHTML = `<div class="hd"><span class="tag st-${esc(c.status)}">${esc(c.status)}</span><b title="${esc(c.question)}">${esc(c.title || c.question)}</b><span class="dim">${esc(c.view || "")}</span></div>
      ${S.openCheck === c.id ? `<div style="margin:4px 0">${esc(c.question)}</div>
      <div class="row">${["open", "ok", "changed", "comment"].map((s) => `<button data-st="${s}" class="${c.status === s ? "on" : ""}">${s}</button>`).join("")}</div>
      <textarea data-ans placeholder="your answer / comment">${esc(c.answer || "")}</textarea>
      <div class="row"><span class="dim">from ${esc(c.by || "claude")}</span><button data-cdel class="bad">delete</button></div>` : ""}`;
    d.querySelector(".hd").onclick = () => { S.openCheck = S.openCheck === c.id ? null : c.id; goCheck(c); };
    d.querySelectorAll("[data-st]").forEach((b) => (b.onclick = () => { c.status = b.dataset.st; c.by_user = true; changed(); }));
    const ta = d.querySelector("[data-ans]"); if (ta) ta.onchange = () => { c.answer = ta.value; if (c.status === "open") c.status = "comment"; changed(); };
    const del = d.querySelector("[data-cdel]"); if (del) del.onclick = () => { if (confirm("delete this check?")) { S.A.checks.splice(S.A.checks.indexOf(c), 1); changed(); } };
    el.appendChild(d);
  }
}
function goCheck(c) {
  S.hl = S.openCheck ? ["check:" + c.id, ...(c.refs || [])] : null;
  if (S.openCheck && c.view && S.views[c.view]) {
    S.view = c.view;
    if (c.box) { const W = cv.clientWidth, H = cv.clientHeight, [x0, y0, x1, y1] = c.box, s = Math.min(W / (x1 - x0), H / (y1 - y0)) * 0.9;
      S.zoom[c.view] = { s, x: W / 2 - (x0 + x1) / 2 * s, y: H / 2 - (y0 + y1) / 2 * s }; }
    for (const r of c.refs || []) { const [k, id] = r.split(":"); if (k === "layer") S.activeLayer = id; if (k === "point") S.activePoint = id; if (k === "axis") S.activeAxis = id; }
  }
  renderPanels(); draw();
}
let soT = 0; function scheduleSaveOnly() { S.dirty = true; $("saveState").textContent = "unsaved"; clearTimeout(soT); soT = setTimeout(save, 1000); }

$("addPoint").onclick = () => { newPoint(); setMode("point"); changed(); };
$("addAxis").onclick = () => { newAxis(); setMode("axis"); changed(); };
$("addCheck").onclick = () => {
  const q = prompt("note / question (it gets a marker at the centre of the screen; drag it with Select)"); if (!q) return;
  const c = { id: uid("c"), title: q.slice(0, 60), question: q, view: S.view, xy: toImg([cv.clientWidth / 2, cv.clientHeight / 2]), status: "open", by: "user", refs: [] };
  S.A.checks.push(c); S.openCheck = c.id; changed();
};
$("addLayer").onclick = () => {
  const names = Object.keys(S.photos), vs = Object.keys(S.views).filter((n) => n !== S.view && S.views[n].cam);
  const f = prompt("photo file (B7.1_part_photos) or view:<name> (another manual view):\n" + names.join("\n") + "\n" + vs.map((n) => "view:" + n).join("\n"), names[0] || ""); if (!f) return;
  const v = S.views[S.view];
  if (f.startsWith("view:")) {
    const sv = f.slice(5).trim(); if (!S.views[sv] || !S.views[sv].cam) { toast("no fitted view " + sv); return; }
    const L = { id: uid("ly"), label: sv + " on " + S.view, source_view: sv, view: S.view, style: "difference", opacity: 1, thr: 200, fit: "similarity",
      piv_img: [0, 0], piv_ref: [0, 0], rot: 0, sx: 1, sy: 1, sh: 0, pairs: [], visible: true };
    const r = placeFromCams(L); S.A.layers.push(L); S.activeLayer = L.id; toast(r); setMode("pair"); changed(); return;
  }
  if (!S.photos[f]) { toast("no photo " + f); return; }
  const [w, h] = S.photos[f], s = Math.min(v.size[0] / w, v.size[1] / h) * 0.5;
  const L = { id: uid("ly"), label: f.replace(/\.\w+$/, ""), image: f, view: S.view, style: "tint", opacity: 0.55, thr: 200, fit: "scale_xy",
    piv_img: [w / 2, h / 2], piv_ref: [v.size[0] / 2, v.size[1] / 2], rot: 0, sx: s, sy: s, sh: 0, pairs: [], visible: true };
  S.A.layers.push(L); S.activeLayer = L.id; setMode("pair"); changed();
};
$("btnSave").onclick = () => { S.dirty = true; save(); };
$("btnReload").onclick = () => { if (!S.dirty || confirm("discard unsaved changes?")) load(true); };
$("btnHelp").onclick = () => { const h = $("help"); h.style.display = h.style.display === "block" ? "none" : "block"; };
["opRef", "opEdges", "opShade", "showHP", "showHPL", "showLabels", "hpFilter"].forEach((id) => ($(id).oninput = draw));
$("previewCams").onchange = () => { S.previewCams = $("previewCams").checked; applyCamPreview(); recompute(); draw(); };
setMode("select");
load(true);
