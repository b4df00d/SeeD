"""Weighs a car part by part and puts its centre of mass in setup files.

Bought parts have the weight their makers publish. The chassis and the shocks weigh their volume in metal or carbon, and
everything else counts as plastic. Parts are drawn solid where the real ones have pockets, ribs and hollows: these volumes
only share out what is left of the car's own weight, the setup's mass.
The wheels are moved from the design pose to the setup's ride height: they are a seventh of the car.
"""
import re
from dataclasses import dataclass

from mathutils import Vector

import geometry as g

# g/cm3
PLASTIC = 1.2
ALUMINIUM = 2.75
DENSITIES = {"CarbonFibre": 1.55, "Steel": 7.8, "SteelBlack": 7.8, "ShockShaft": 7.8, "ShockSpring": 7.8,
             "NylonBlack": PLASTIC, "NylonLinks": PLASTIC, "NylonWhite": PLASTIC, "SpringGreen": 7.8}
CHASSIS = ("Plate", "KickUp", "Rails", "WeightPlate")  # with the shocks, the parts weighed in their own materials

# (assembly, part) -> grams. A car module may add its own.
WEIGHTS = {
    ("Electronics", "Battery"): 205,  # Reedy Zappers SG4 shorty 4800 mAh
    ("Electronics", "Motor"): 149,    # Reedy Sonic 540-SP5 13.5T
    ("Electronics", "ESC"): 45,       # Reedy Blackbox 610R, without wires
    ("Electronics", "Servo"): 52,     # Reedy RT1705A, low profile
    ("Electronics", "Receiver"): 8,   # estimated
    ("Electronics", "Fan"): 10,       # estimated
}
WHEELS = {"FrontWheel": 40, "RearWheel": 62}  # tire, foam, rim and nut, estimated

# Share of the wheel's travel each assembly follows.
FOLLOWS = {"Wheel": 1, "Hub": 1, "Knuckle": 1, "Arm": .5, "CamberLink": .5, "SteeringLink": .5, "Shock": .5, "Pushrod": .5}


@dataclass
class Part:
    assembly: str
    name: str
    grams: float
    centre: Vector  # mm, in the design pose
    published: bool


def density(assembly, name, material):
    if name in CHASSIS or "Shock_" in assembly:
        return DENSITIES.get(material, ALUMINIUM)
    return PLASTIC


def drawn(assembly, name, bm, slots):
    """(grams, centre) of a part from the signed tetrahedra under its triangles, material by material."""
    volumes, moments = {}, {}
    for a, b, c in bm.calc_loop_triangles():
        p, q, r = a.vert.co, b.vert.co, c.vert.co
        volume = p.dot(q.cross(r)) / 6000
        material = slots[a.face.material_index]
        volumes[material] = volumes.get(material, 0) + volume
        moments[material] = moments.get(material, Vector()) + volume * (p + q + r) / 4
    grams, moment = 0, Vector()
    for material, volume in volumes.items():
        weight = density(assembly, name, material) * (1 if volume > 0 else -1)
        grams += volume * weight
        moment += moments[material] * weight
    return grams, moment / grams


def weigh(car):
    weights = {**WEIGHTS, **getattr(car, "WEIGHTS", {})}
    parts = []
    for (assembly, name), bm in g.parts.items():
        if not name.endswith(g.DETAILED):
            grams, centre = drawn(assembly, name, bm, g.partSlots[assembly, name])
            known = weights.get((assembly, name))
            parts.append(Part(assembly, name, known or grams, centre, known is not None))
    for kind, grams in WHEELS.items():
        for side in "LR":
            wheel = [p for p in parts if p.assembly == f"{kind}_{side}"]
            total = sum(p.grams for p in wheel)
            for p in wheel:
                p.grams, p.published = p.grams * grams / total, True
    return parts


def fit(parts, mass):
    """The share of the drawn weight that makes the whole car weigh mass."""
    published = sum(p.grams for p in parts if p.published)
    return (mass - published) / sum(p.grams for p in parts if not p.published)


def wheel_travel(car, setup, end):
    """How far a wheel is above its design pose once the car stands at its ride height, in mm."""
    standing = float(setup["tireDiameter" + end]) / 2 - float(setup["rideHeight" + end])
    return standing - (car.hardpoints()[end.lower() + "WheelCenter"].z - car.RIDE_HEIGHT)


def centre_of_mass(car, parts, setup):
    mass = float(setup["mass"]) * 1000
    share = fit(parts, mass)
    moment = Vector()
    for p in parts:
        kind = p.assembly.rpartition("_")[0]
        follows = next((s for name, s in FOLLOWS.items() if kind.endswith(name)), 0)
        lift = follows * wheel_travel(car, setup, "Rear" if kind.startswith("Rear") else "Front")
        moment += p.grams * (1 if p.published else share) * (p.centre + Vector((0, 0, lift)))
    return moment / mass


def values(path):
    with open(path) as f:
        return dict(re.findall(r"^(\w+) = (.+)$", f.read(), re.M))


def write(path, centre):
    with open(path, newline="") as f:
        text = f.read()
    text, count = re.subn(r"^centerOfMass = [^\r\n]+", f"centerOfMass = 0 {centre.z / 1000:.4f} {-centre.y / 1000:.4f}", text, flags=re.M)
    assert count == 1, path
    with open(path, "w", newline="") as f:
        f.write(text)


def run(car, setups, writing):
    parts = weigh(car)
    for assembly in dict.fromkeys(p.assembly for p in parts if not p.assembly.endswith("_R")):
        members = [p for p in parts if p.assembly == assembly]
        print(f"{assembly:18}{sum(p.grams for p in members):7.1f} g  " + ", ".join(f"{p.name} {p.grams:.1f}" for p in members))
    points = car.hardpoints()
    front, rear = points["frontWheelCenter"].y, points["rearWheelCenter"].y
    for path in setups:
        setup = values(path)
        centre = centre_of_mass(car, parts, setup)
        _, z, forward = (float(v) * 1000 for v in setup["centerOfMass"].split())
        print(f"[{car.NAME}] {path}: drawn parts at {100 * fit(parts, float(setup['mass']) * 1000):.0f}% of {sum(p.grams for p in parts):.0f} g")
        for label, height, y in (("was", z, -forward), ("now", centre.z, centre.y)):
            print(f"  {label} {height:.1f} {-y:.1f}: {height - car.RIDE_HEIGHT:.1f} mm above the chassis bottom, "
                  f"{100 * (y - front) / (rear - front):.1f}% on the rear wheels")
        if writing:
            write(path, centre)
