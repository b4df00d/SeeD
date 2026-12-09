"""Blender -b B7.1_model.blend --python export_geom.py -- <out.npz>
Dumps every mesh object as triangles in the build frame (mm, +X right, +Y up, +Z forward), for the numpy camera fitter."""
import bpy, sys, numpy as np
out = sys.argv[sys.argv.index("--") + 1]
dg = bpy.context.evaluated_depsgraph_get()
names, V, T, off = [], [], [], 0
for o in bpy.data.objects:
    if o.type != "MESH" or (o.name in ("Ground", "Wing") or o.name.startswith("Body")):          # no manual view has the body
        continue
    m = o.evaluated_get(dg).to_mesh()
    m.calc_loop_triangles()
    n = len(m.vertices)
    v = np.empty(n * 3, np.float32); m.vertices.foreach_get("co", v); v = v.reshape(n, 3)
    M = np.array(o.matrix_world, np.float32)
    v = v @ M[:3, :3].T + M[:3, 3]
    v = np.stack([-v[:, 0], v[:, 2], -v[:, 1]], 1) * 1000.0          # Blender (m) -> build frame (mm)
    t = np.empty(len(m.loop_triangles) * 3, np.int32); m.loop_triangles.foreach_get("vertices", t)
    names.append(o.name); V.append(v); T.append(t.reshape(-1, 3))
    o.evaluated_get(dg).to_mesh_clear()
# the hardpoint empties ("HP <key> R/L"; axis empties carry "axis_of" = their base point's key), for the alignment tool
hpn, hpp, hpa = [], [], []
for o in bpy.data.objects:
    if o.type == "EMPTY" and o.name.startswith("HP "):
        q = o.matrix_world.translation
        hpn.append(o.name[3:]); hpp.append([-q.x * 1000.0, q.z * 1000.0, -q.y * 1000.0]); hpa.append(str(o.get("axis_of", "")))
np.savez_compressed(out, names=np.array(names), counts=np.array([len(t) for t in T]),
                    verts=np.concatenate(V), vcounts=np.array([len(v) for v in V]), tris=np.concatenate(T),
                    hp_names=np.array(hpn), hp_pos=np.array(hpp, np.float64).reshape(-1, 3), hp_axis_of=np.array(hpa))
print("EXPORTED", len(names), "objects", sum(len(t) for t in T), "tris,", len(hpn), "hardpoints")
