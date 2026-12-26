# Trees with roots: they run out from the trunk, turn along the kerb, lift the lawn and the slabs of the sidewalk.
import math
import numpy as np
import colliders, paving, plants
from gltf import Mesh, UP, vec
from layout import CURB, VERGE, WALK, garden, garden_half, off_the_lanes, smooth, street, surface, swell
from world import ground, kerb_is_whole, put, scene, unseen

trunk = colliders.turned("collider_trunk", [(0.30, -0.10), (0.21, 0.25), (0.17, 2.2)], 12)
planted = []                                # (x, z) of every tree with roots


def blocked(x, z):
    """A lane, a driveway, something built."""
    j, i = int((z - ground.z[0, 0]) / ground.STEP + 0.5), int((x - ground.x[0, 0]) / ground.STEP + 0.5)
    distance, along = street.nearest(x, z)
    if ground.lane[j, i] < 0.45 or distance < CURB:
        return True
    if distance < WALK:
        side = 1 if np.dot(np.array([x, z]) - street.at(float(along))[0], street.at(float(along), 1.0)[0] - street.at(float(along))[0]) > 0 else -1
        return not kerb_is_whole(float(along), side, 0.75)
    return bool(ground.taken[j, i])


def run(rng, x, z, heading, radius, long, start=0.0):
    """One root and its branches, as arrays of (x, z, radius)."""
    points, count, turn = [], int(long / 0.08), 0.0
    for k in range(count):
        r = radius * (1 - k / count) ** 0.8 + 0.006
        points.append((x, z, r))
        turn = 0.7 * turn + rng.normal(0, 0.10)
        heading += turn
        ahead = lambda: (x + 0.08 * math.cos(heading), z + 0.08 * math.sin(heading))
        distance, along = street.nearest(*ahead())
        if distance < CURB + 0.07 + r:      # the kerb: along it
            t = street.at(float(along))[1]
            t = t if t[0] * math.cos(heading) + t[1] * math.sin(heading) > 0 else -t
            away = np.array([x, z]) - street.at(float(along))[0]
            heading = math.atan2(*(t + 0.12 * away / np.hypot(*away))[::-1])
        nx, nz = ahead()
        if k * 0.08 > 0.35 and blocked(nx, nz):
            break
        if radius > 0.03 and k * 0.08 > 0.3 and rng.random() < 0.11:
            yield from run(rng, x, z, heading + rng.choice([-1, 1]) * rng.uniform(0.4, 0.8), r * 0.62, (long - k * 0.08) * rng.uniform(0.4, 0.8))
        x, z = nx, nz
    if len(points) > 3:
        yield np.array(points)


def lift(x, z, lines, scale):
    """The mound at the foot of the trunk and a ridge over every root. The road, the kerb and the lanes stay as they are."""
    points = np.concatenate(lines)

    def shape(X, Z):
        distance = street.nearest(X, Z)[0]
        y = 0.055 * scale * np.exp(-(np.hypot(X - x, Z - z) / 0.55) ** 2)
        for px, pz, r in points:
            y = np.maximum(y, y * 0.6 + 0.75 * r * np.exp(-((X - px) ** 2 + (Z - pz) ** 2) / max(2.3 * r, 0.085) ** 2))
        return y * smooth(0.25, 0.7, off_the_lanes(X, Z)) * smooth(CURB + 0.01, CURB + 0.22, distance) * (1 - smooth(VERGE - 0.12, VERGE, distance) * (distance < WALK + 0.3))
    swell.lift(x, z, 3.4, shape)


def grow(x, z, yaw, kind, scale):
    """The roots of a tree already chosen: the ground first, then what shows above it."""
    rng = np.random.default_rng(int(abs(x) * 971 + abs(z) * 131))
    lines = []
    for a in plants.root_angles(kind):
        heading = a - yaw                   # the mesh turns by yaw about Y
        reach = rng.uniform(0.75, 1.0)
        lines += list(run(rng, x + 0.20 * scale * math.cos(heading), z + 0.20 * scale * math.sin(heading), heading, rng.uniform(0.050, 0.085) * scale, reach * rng.uniform(1.3, 2.9) * scale))
    lift(x, z, lines, scale)
    if street.nearest(x, z)[0] < WALK:
        paving.raise_slabs(x, z, rng)
    m, tops = Mesh("roots_%d" % len(planted)), []
    for line in lines:
        s = np.arange(len(line)) * 0.08
        dive = 0.5 + 0.5 * np.sin(s * rng.uniform(3.0, 5.0) + rng.uniform(0, 6))       # in and out of the ground
        distance = street.nearest(line[:, 0], line[:, 1])[0]
        depth = line[:, 2] * (0.15 + 0.85 * dive * smooth(0.25, 0.9, s)) + 0.25 * smooth(VERGE - 0.14, VERGE + 0.02, distance) * (1 - smooth(WALK + 0.1, WALK + 0.35, distance))       # under the sidewalk
        y = surface(line[:, 0], line[:, 1]) - depth
        if line[0, 2] > 0.045 * scale:      # out of the trunk
            y = y + 0.07 * scale * np.exp(-s / 0.12)
        tops.append(np.column_stack([line, y + line[:, 2] - surface(line[:, 0], line[:, 1])]))
        m.tube("bark", np.stack([line[:, 0], y, line[:, 1]], 1), line[:, 2] * rng.uniform(0.86, 1.14, len(line)), 9, caps=False)
    rows, uv, turn = [], [], np.linspace(0, 2 * math.pi, 41)
    for f in np.linspace(1, 0.05, 9):       # nothing grows under it
        px, pz = x + 0.68 * f * np.cos(-turn), z + 0.68 * f * np.sin(-turn)
        rows.append(np.stack([px, surface(px, pz) + 0.006, pz], 1))
        uv.append(np.stack([0.5 + 0.5 * f * np.cos(turn), 0.5 + 0.5 * f * np.sin(turn)], 1))
    m.grid("earth", rows, uv)
    scene.add("Foliage", m)
    ridges(x, z, np.concatenate(tops))
    planted.append((x, z))


def ridges(x, z, tops):
    """The roots as the wheels feel them: as high as they look, their sides eased to 30 degrees. tops: (x, z, radius, height above the ground)."""
    u, v = (np.arange(round((c - 3.4) / 0.05), round((c + 3.4) / 0.05)) * 0.05 for c in (x, z))
    X, Z = np.meshgrid(u, v)
    y = np.zeros(X.shape)
    for px, pz, r, high in tops[tops[:, 3] > 0.004]:
        y = np.maximum(y, high * np.maximum(0, 1 - ((X - px) ** 2 + (Z - pz) ** 2) / max(2.7 * high, 1.5 * r, 0.08) ** 2) ** 2)
    y *= street.nearest(X, Z)[0] > CURB + 0.04
    over = y > 0.002
    m = Mesh("collider_roots_%d" % len(planted))
    m.surface("asphalt", u, v, surface(X, Z) - 0.004 + y, over[:-1, :-1] | over[1:, :-1] | over[:-1, 1:] | over[1:, 1:])
    unseen.add("Colliders", m)


def plant(mesh, kind, x, z, yaw, scale=1.0, room=0.6):
    """A tree the cars go near: its roots, its trunk to hit."""
    grow(x, z, yaw, kind, scale)
    put(mesh, x, z, yaw, scale, "Foliage", clear=room)
    unseen.add("Colliders", trunk, x, float(surface(x, z)), z, yaw, scale)
