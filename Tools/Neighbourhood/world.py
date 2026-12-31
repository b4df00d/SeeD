# The scene being built, what already stands where, and the ways to put something in it.
import math
import numpy as np
import colliders, props
from gltf import Mesh, Scene, UP, unit, vec
from layout import LAWNS, garden, CURB, EDGE_X, EDGE_Z, FELT, GUTTER, VERGE, WALK, dug, height, off_the_lanes, outside, rough, street, surface
from materials import MATERIALS


class Ground:
    """What stands where, on a 0.25 m grid, so that nothing is planted through anything else."""
    STEP = 0.25

    def __init__(self):
        self.x, self.z = np.meshgrid(np.arange(-EDGE_X, EDGE_X, self.STEP) + self.STEP / 2, np.arange(-EDGE_Z, EDGE_Z, self.STEP) + self.STEP / 2)
        self.distance, self.along = street.nearest(self.x, self.z)
        self.lane = off_the_lanes(self.x, self.z)
        self.taken = (self.distance < WALK + 0.05) | (self.lane < 0.30) | (dug(self.x, self.z) > 0.02)

    def rectangle(self, x, z, yaw, x0, x1, z0, z1):
        c, s = math.cos(yaw), math.sin(yaw)
        w = self.window(x, z, math.hypot(max(abs(x0), abs(x1)), max(abs(z0), abs(z1))))
        dx, dz = self.x[w] - x, self.z[w] - z
        lx, lz = dx * c - dz * s, dx * s + dz * c
        inside = np.zeros(self.x.shape, bool)
        inside[w] = (lx > x0) & (lx < x1) & (lz > z0) & (lz < z1)
        return inside

    def window(self, x, z, radius):
        """The part of the grid around a point."""
        i, j, r = int((x + EDGE_X) / self.STEP), int((z + EDGE_Z) / self.STEP), int(radius / self.STEP) + 2
        return np.s_[max(j - r, 0):j + r, max(i - r, 0):i + r]

    def take(self, x, z, radius):
        w = self.window(x, z, radius)
        self.taken[w] |= np.hypot(self.x[w] - x, self.z[w] - z) < radius

    def free(self, x, z, radius):
        w = self.window(x, z, radius)
        return abs(x) < EDGE_X - 1 and abs(z) < EDGE_Z - 1 and not (self.taken[w] & (np.hypot(self.x[w] - x, self.z[w] - z) < radius)).any()


ground = Ground()
scene = Scene("CricketHollow", MATERIALS)
unseen = Scene("CricketHollowColliders", MATERIALS)     # the smooth colliders, a scene of their own
stand_ins = colliders.jumps(props)                      # prop -> its collider
eased = Mesh("collider_edges")                          # driveways, lanes and the sidewalks' far edge, eased into the lawn
rng = np.random.default_rng(7)
kerbside = []                               # (s, side) of what stands on the verge
paved = []                                  # (x, z, yaw, x0, x1, z0, z1) of the driveways and the deck: a lane stops at their edge
lowered = []                                # (x, z, half width) of the lowered kerbs, at the gutter
meshes = {}


def shared(function, name, *args):
    """One mesh per name, however many times it is placed, in this scene and in the others."""
    if name not in meshes:
        meshes[name] = function(name, *args)
        meshes[name].prop = True
    return meshes[name]


def frame(yaw):
    """Right and forward of what is turned by yaw: its X and Z."""
    return np.array([math.cos(yaw), -math.sin(yaw)]), np.array([math.sin(yaw), math.cos(yaw)])


def rest(x, z, yaw, flat=None, ground_height=surface):
    """Where something stands: its height and its up. flat: half the width and length of what lies on the
    ground, on the plane through its corners; without it, upright."""
    if flat is None:
        return float(ground_height(x, z)), UP
    right, ahead = frame(yaw)
    w, l = flat
    corners = np.array([right * a * w + ahead * b * l for a in (-1, 1) for b in (-1, 1)])
    y = np.asarray(ground_height(x + corners[:, 0], z + corners[:, 1]), float)
    across, along = (y[2] + y[3] - y[0] - y[1]) / (4 * w), (y[1] + y[3] - y[0] - y[2]) / (4 * l)
    return float(y.mean()), unit(UP - vec(right[0], 0, right[1]) * across - vec(ahead[0], 0, ahead[1]) * along)


def add(group, mesh, x, y, z, yaw=0.0, scale=1.0, up=UP):
    """Solid: seen and hit as it is. Foliage: seen only. Detail: seen, its stand-in is hit."""
    if mesh.name in stand_ins:
        group = "Detail"
        if stand_ins[mesh.name]:
            unseen.add("Colliders", stand_ins[mesh.name], x, y, z, yaw, scale, up)
    scene.add(group, mesh, x, y, z, yaw, scale, up)


def put(mesh, x, z, yaw=0.0, scale=1.0, group="Solid", lift=0.0, clear=0.0, flat=None):
    y, up = rest(x, z, yaw, flat)
    add(group, mesh, x, y + lift, z, yaw, scale, up)
    if clear:
        ground.take(x, z, clear)


def on_path(path, s, offset=0.0, turn=0.0):
    """x, z, yaw there. turn 0: +Z looks down the path, in the racing direction."""
    p, t = path.at(s, offset)
    return p[0], p[1], math.atan2(t[0], t[1]) + turn


def on_street(mesh, s, offset, turn=0.0, **how):
    put(mesh, *on_path(street, s, offset, turn), **how)
    if CURB < abs(offset) < VERGE:
        kerbside.append((s, math.copysign(1, offset)))


def verge_is_free(s, side, gap):
    """Nothing else on the verge within gap metres."""
    return all(which != side or abs(s - r) > gap for r, which in kerbside)


def kerb_is_whole(s, side, gap):
    """No lowered kerb within gap metres."""
    p = street.at(s, side * GUTTER)[0]
    return all(math.hypot(p[0] - x, p[1] - z) - half > gap for x, z, half in lowered)


# ---------------------------------------------------------------- what the cars push around

SPHERE = "[CollisionShape]\nshapeType = 1\nhalfExtent = {0} 0 0\noffset = 0 {0} 0"
BODY = "[RigidBody]\nmotionType = 2\nstartAsleep = 1\nmass = {mass}\nfriction = {friction}\nrestitution = {bounce}\nlinearDamping = {drag}\nangularDamping = {spin}\n"


def loose(mesh, x, z, yaw=0.0, mass=0.1, radius=None, hull=None, lift=0.004, flat=None, friction=0.5, bounce=0.2, drag=0.15, spin=0.4):
    """radius: a ball standing on its origin. hull: any other shape, a convex mesh."""
    y, up = rest(x, z, yaw, flat)
    body = BODY.format(mass=mass, friction=friction, bounce=bounce, drag=drag, spin=spin)
    shape = SPHERE.format(radius) if radius else "[CollisionShape]\nshapeType = 6"
    scene.add_loose("Loose", mesh, body + shape, x, y + lift, z, yaw, up, hull)


# ---------------------------------------------------------------- strips that follow the ground

def lawn_height(x, z, up=0.0):
    """The lawn plus up, for arrays; hidden under the sidewalk."""
    distance = street.nearest(x, z)[0]
    return np.where(distance > WALK - 0.35, height(x, z, distance) + up, surface(x, z) - 0.10)


def to_the_sidewalk(x, z, yaw, u, z0, z1):
    """Where the lines u of a slab from z0 to z1 reach the sidewalk, or its end."""
    right, ahead = frame(yaw)
    v = np.linspace(z0, z1, 400)[:, None]
    there = street.nearest(x + u * right[0] + v * ahead[0], z + u * right[1] + v * ahead[1])[0] < WALK + 0.004
    return np.where(there.any(0), v[there.argmax(0), 0], z1)


def slab(m, material, x, z, yaw, x0, x1, z0, z1, lift=0.02):
    """A driveway or path following the ground, in the frame of a house."""
    right, ahead = frame(yaw)

    def points(u, share, up, out=0.0):
        """share: 0 at z0, 1 at its other end, wherever that is on the line u; out: metres further."""
        u = np.asarray(u, float)
        v = z0 + (to_the_sidewalk(x, z, yaw, u, z0, z1) - z0) * np.asarray(share, float)[:, None] + np.reshape(out, (-1, 1))
        u = np.broadcast_to(u, v.shape)
        px, pz = x + u * right[0] + v * ahead[0], z + u * right[1] + v * ahead[1]
        return np.stack([px, lawn_height(px, pz, up), pz], 2)
    us, share = np.linspace(x0, x1, max(5, int((x1 - x0) / 0.25))), np.linspace(1, 0, max(2, int(abs(z1 - z0) / 0.25)))
    m.grid(material, points(us, share, lift))
    for u, order in ((x0, 1), (x1, -1)):    # its edges
        m.grid(material, np.stack([points([u], share, up)[:, 0] for up in (lift, -0.05)])[::order])
    ease = 0.35                             # the collider goes down into the lawn on all sides
    up = np.full((len(share) + 2, len(us) + 2), -0.012)
    up[1:-1, 1:-1] = lift
    eased.grid("asphalt", points([x0 - ease, *us, x1 + ease], [1, *share, 0], up, [ease, *np.zeros(len(share)), -ease]))


def bare(path, offset, margin=0.0):
    """Where a line beside a path is on open ground, past the sidewalk and off what is paved: [(from, to)] in metres along it."""
    S = np.arange(0, path.length, 0.05)
    x, z = np.array([path.at(s, offset)[0] for s in S]).T
    out = (street.nearest(x, z)[0] > WALK + margin) & np.all([outside(way, x, z) > margin for way in paved], axis=0)
    cuts = np.flatnonzero(np.diff(np.concatenate([[0], out, [0]])))
    return [(S[a], S[b - 1]) for a, b in zip(cuts[::2], cuts[1::2]) if S[b - 1] - S[a] > 1.5]


def gravel(path, offset, margin=0.0):
    """The part of it that is gravel: the garden's lane crosses the lawn."""
    cuts = [0, *np.ravel(LAWNS if path is garden else []), path.length]
    return [(max(a, start), min(b, end)) for start, end in bare(path, offset, margin) for a, b in zip(cuts[::2], cuts[1::2]) if min(b, end) > max(a, start) + 1.5]


def off_the_street(path, offset, margin=0.0):
    """From and to where a line beside a path is on open ground."""
    stretches = bare(path, offset, margin)
    return stretches[0][0], stretches[-1][1]


def lane(name, material, path, half, lift):
    """What the cars drive on off the street, on the open ground. In short pieces, which keep their
    shape when the engine simplifies them. half: its half width at s metres."""
    def points(stretch, parts, step, reach, sunk, bumps):
        edge = (np.abs(parts) < 1)[:, None]
        ends = np.array([gravel(path, o * reach)[stretch] for o in parts * half(0)])
        S = np.linspace(ends[:, 0], ends[:, 1], int(np.ptp(ends[len(ends) // 2]) / step), axis=1)
        across = parts[:, None] * half(S)
        P = np.array([[path.at(s, o * reach)[0] for s, o in zip(*rows)] for rows in zip(S, across)])
        ends = np.clip(np.minimum(S - S[:, :1], S[:, -1:] - S) / 0.4, 0, 1)
        return np.stack([P[..., 0], height(P[..., 0], P[..., 1]) + sunk + (lift - sunk + bumps(P[..., 0], P[..., 1])) * edge * ends, P[..., 1]], 2), np.stack([S, -across], 2)
    for stretch in range(len(gravel(path, 0.0))):
        P, uv = points(stretch, np.array([-1, -0.93, -0.55, -0.2, 0.2, 0.55, 0.93, 1]), 0.3, 1.0, -0.004, lambda x, z: 0)
        cuts = np.linspace(0, P.shape[1] - 1, round(P.shape[1] * 0.3 / 6) + 1).astype(int)
        for k, (a, b) in enumerate(zip(cuts, cuts[1:])):
            m = Mesh("%s_%d_%d" % (name, stretch, k))
            m.grid(material, P[:, a:b + 1], uv[:, a:b + 1])
            scene.add("Detail", m)
        eased.grid("asphalt", points(stretch, np.array([-1, *np.linspace(-0.93, 0.93, 27), 1]), 0.11, 1.12, -0.012, lambda x, z: rough(x, z) - FELT / 2)[0])
