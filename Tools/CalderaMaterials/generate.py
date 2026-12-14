"""Materials for a Caldera prefab, as a USD layer over it.

Caldera binds no materials: each GeomSubset's name is its material's name. This writes a layer
that sublayers the prefab, defines one material per name (UsdPreviewSurface + MaterialX OpenPBR,
like Blender's USD writer) and binds every subset. Names come from <prefab>.tsv: a downloaded
LivePBR sample (its base colour factor tints it to a colour, its uv scale matches Caldera's texel
density), flat parameters, or skip.
Other names get a flat material from keywords. Meshes drawing only skipped names are made
invisible. A sun and a camera framing the prefab are added under /CalderaPreview.

Run with Blender's Python (it has pxr, OpenImageIO and numpy):
    python.exe -I generate.py <mapping.tsv> <prefab.usd> <out.usda>
Textures are read from <out dir>/textures/<slug>/.
"""
import sys, os, math, statistics, collections
import numpy as np
import OpenImageIO as oiio
from pxr import Usd, UsdGeom, UsdShade, UsdLux, Sdf, Gf

TOOL_DIR = os.path.dirname(os.path.abspath(__file__))

# name keywords -> flat material (sRGB colour, roughness, metalness), first match wins
SKIP_KEYWORDS = ["decal", "_dec", "stain", "grunge", "leaking", "puddle", "footprint", "_alpha", "wire_end",
                 "cracks_corner", "foliage", "plant", "bush", "grass", "fern", "flower", "alocasia", "leafs"]
FLAT_KEYWORDS = [
    (["glass"], "#ffffff", 0.0, 0.0),
    (["wood", "crate", "chair", "table", "desk", "furniture", "barrier", "frame", "door_wood"], "#6b4a30", 0.55, 0.0),
    (["metal", "iron", "steel", "bracket", "rail", "scaffold", "cart", "locker", "padlock", "hammer", "tool",
      "vent", "cable", "fence", "alarm", "fixture", "lamp", "light", "trash_can", "shelf", "hanger"], "#8a8a8a", 0.45, 1.0),
    (["fabric", "pillow", "towel", "clothes", "curtain", "luggage", "boots", "cushion"], "#8a7a6a", 0.9, 0.0),
    (["book", "magazine", "paper", "sign", "painting"], "#b8aa90", 0.8, 0.0),
    (["pottery", "terracotta", "planter"], "#a0583a", 0.8, 0.0),
    (["porcelain", "cup", "ceramic"], "#e8e4dc", 0.2, 0.0),
    (["window"], "#e8e4dc", 0.4, 0.0),
    (["roof"], "#8a3a2a", 0.8, 0.0),
    (["food", "fruit", "pineapple"], "#c8a040", 0.6, 0.0),
    (["bag", "container", "plastic"], "#4060a0", 0.6, 0.0),
]
DEFAULT_FLAT = ("#808080", 0.6, 0.0)
SUN_INTENSITY = 44.85        # the calibration scenes' Blender sun, as Blender's USD writer stores it


def srgb_to_linear(c):
    c = np.asarray(c, dtype=np.float64)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def linear_to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1.0 / 2.4) - 0.055)


def hex_colour(h):
    h = h.lstrip("#")
    return [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]


def read_mapping(path):
    mapping = {}
    for line in open(path, encoding="utf-8"):
        if not line.strip() or line.startswith("#"):
            continue
        cols = line.rstrip("\n").split("\t") + [""] * 4
        mapping[cols[0]] = (cols[1], cols[2], float(cols[3]) if cols[3] else None, float(cols[4]) if cols[4] else None)
    return mapping


def read_sample_sizes():
    sizes = {}
    for line in open(os.path.join(TOOL_DIR, "samples.tsv"), encoding="utf-8"):
        if line.strip() and not line.startswith("#"):
            slug, size = line.split("\t")
            sizes[slug] = float(size)
    return sizes


def flat_for(name):
    if any(k in name for k in SKIP_KEYWORDS):
        return None
    for keys, colour, roughness, metal in FLAT_KEYWORDS:
        if any(k in name for k in keys):
            return colour, roughness, metal
    return DEFAULT_FLAT


def survey(stage):
    """Every material-bound subset per name, every mesh's subset names, and the metres one UV unit
    covers per name (median over sampled face edges)."""
    subsets = collections.defaultdict(list)
    meshNames = {}
    metresPerUV = collections.defaultdict(list)
    xforms = UsdGeom.XformCache()
    metres = UsdGeom.GetStageMetersPerUnit(stage)
    for prim in stage.Traverse():
        if prim.GetTypeName() != "Mesh" or UsdGeom.Imageable(prim).ComputePurpose() != UsdGeom.Tokens.default_:
            continue
        subs = [c for c in prim.GetChildren() if c.GetTypeName() == "GeomSubset"
                and c.GetAttribute("familyName").Get() == "materialBind"]
        if not subs:
            continue
        meshNames[prim.GetPath()] = [s.GetName() for s in subs]
        mesh = UsdGeom.Mesh(prim)
        points = mesh.GetPointsAttr().Get()
        corners = mesh.GetFaceVertexIndicesAttr().Get()
        counts = mesh.GetFaceVertexCountsAttr().Get()
        st = UsdGeom.PrimvarsAPI(prim).GetPrimvar("st")
        uv = st.ComputeFlattened() if st else None
        faceVarying = st and st.GetInterpolation() == UsdGeom.Tokens.faceVarying
        scale = xforms.GetLocalToWorldTransform(prim).TransformDir(Gf.Vec3d(1, 0, 0)).GetLength() * metres
        starts = np.concatenate([[0], np.cumsum(counts)]) if counts else None
        for s in subs:
            subsets[s.GetName()].append(s.GetPath())
            samples = metresPerUV[s.GetName()]
            if uv is None or points is None or len(samples) > 400:
                continue
            for face in list(s.GetAttribute("indices").Get() or [])[:20]:
                a, b = int(starts[face]), int(starts[face]) + 1
                d3 = (points[corners[b]] - points[corners[a]]).GetLength() * scale
                ua, ub = (uv[a], uv[b]) if faceVarying else (uv[corners[a]], uv[corners[b]])
                d2 = (ub - ua).GetLength()
                if d2 > 1e-6 and d3 > 1e-4:
                    samples.append(d3 / d2)
    return subsets, meshNames, {n: statistics.median(v) for n, v in metresPerUV.items() if v}


class Writer:
    def __init__(self, stage, outDir):
        self.stage = stage
        self.outDir = outDir
        self.tinted = {}

    def texture(self, slug, map):
        path = os.path.join(self.outDir, "textures", slug, f"{slug}_{map}.png")
        return f"./textures/{slug}/{slug}_{map}.png" if os.path.exists(path) else None

    # The base colour factor that brings the sample's linear mean to the target colour
    def tint(self, slug, colour):
        key = (slug, colour)
        if key not in self.tinted:
            image = oiio.ImageBuf(os.path.join(self.outDir, "textures", slug, f"{slug}_BaseColor.png"))
            mean = srgb_to_linear(image.get_pixels(oiio.FLOAT)[..., :3]).reshape(-1, 3).mean(axis=0)
            self.tinted[key] = list(srgb_to_linear(hex_colour(colour)) / np.maximum(mean, 1e-4))
        return self.tinted[key]

    def material(self, path, textures, values, tiling):
        """textures: slot -> file; values: OpenPBR input -> value, for what no texture drives."""
        material = UsdShade.Material.Define(self.stage, path)
        self.preview(material, textures, values, tiling)
        self.openpbr(material, textures, values, tiling)
        return material

    def preview(self, material, textures, values, tiling):
        surface = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("Preview"))
        surface.CreateIdAttr("UsdPreviewSurface")
        material.CreateSurfaceOutput().ConnectToSource(surface.ConnectableAPI(), "surface")
        st = None
        if textures:
            reader = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("uv"))
            reader.CreateIdAttr("UsdPrimvarReader_float2")
            reader.CreateInput("varname", Sdf.ValueTypeNames.Token).Set("st")
            transform = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("uvScale"))
            transform.CreateIdAttr("UsdTransform2d")
            transform.CreateInput("in", Sdf.ValueTypeNames.Float2).ConnectToSource(reader.ConnectableAPI(), "result")
            transform.CreateInput("scale", Sdf.ValueTypeNames.Float2).Set(Gf.Vec2f(tiling, tiling))
            st = transform

        def connect(input, type, slot, channel, colourSpace, scale=None, bias=(0, 0, 0, 0)):
            texture = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("preview_" + slot))
            texture.CreateIdAttr("UsdUVTexture")
            texture.CreateInput("file", Sdf.ValueTypeNames.Asset).Set(textures[slot])
            texture.CreateInput("sourceColorSpace", Sdf.ValueTypeNames.Token).Set(colourSpace)
            texture.CreateInput("st", Sdf.ValueTypeNames.Float2).ConnectToSource(st.ConnectableAPI(), "result")
            if scale:
                texture.CreateInput("scale", Sdf.ValueTypeNames.Float4).Set(Gf.Vec4f(*scale))
                texture.CreateInput("bias", Sdf.ValueTypeNames.Float4).Set(Gf.Vec4f(*bias))
            texture.CreateOutput(channel, type)
            surface.CreateInput(input, type).ConnectToSource(texture.ConnectableAPI(), channel)

        # an input neither textured nor valued keeps its UsdPreviewSurface default
        if "base_color" in textures:
            factor = values.get("base_color", [1.0, 1.0, 1.0])
            connect("diffuseColor", Sdf.ValueTypeNames.Color3f, "base_color", "rgb", "sRGB", (*factor, 1.0))
        elif "base_color" in values: surface.CreateInput("diffuseColor", Sdf.ValueTypeNames.Color3f).Set(Gf.Vec3f(*values["base_color"]))
        if "specular_roughness" in textures: connect("roughness", Sdf.ValueTypeNames.Float, "specular_roughness", "r", "raw")
        elif "specular_roughness" in values: surface.CreateInput("roughness", Sdf.ValueTypeNames.Float).Set(values["specular_roughness"])
        if "base_metalness" in textures: connect("metallic", Sdf.ValueTypeNames.Float, "base_metalness", "r", "raw")
        elif "base_metalness" in values: surface.CreateInput("metallic", Sdf.ValueTypeNames.Float).Set(values["base_metalness"])
        if "geometry_normal" in textures:
            connect("normal", Sdf.ValueTypeNames.Normal3f, "geometry_normal", "rgb", "raw", (2, 2, 2, 1), (-1, -1, -1, 0))
        if "coat_weight" in textures: connect("clearcoat", Sdf.ValueTypeNames.Float, "coat_weight", "r", "raw")
        if "coat_roughness" in textures: connect("clearcoatRoughness", Sdf.ValueTypeNames.Float, "coat_roughness", "r", "raw")
        if values.get("transmission_weight"):
            surface.CreateInput("opacity", Sdf.ValueTypeNames.Float).Set(1.0 - values["transmission_weight"])
            surface.CreateInput("ior", Sdf.ValueTypeNames.Float).Set(1.5)
        if values.get("emission_luminance"):
            e = values["emission_luminance"]
            surface.CreateInput("emissiveColor", Sdf.ValueTypeNames.Color3f).Set(Gf.Vec3f(*(c * e for c in values["emission_color"])))

    def openpbr(self, material, textures, values, tiling):
        surface = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("OpenPBR"))
        surface.CreateIdAttr("ND_open_pbr_surface_surfaceshader")
        material.CreateSurfaceOutput("mtlx").ConnectToSource(surface.ConnectableAPI(), "out")
        colour = {"base_color", "coat_color", "fuzz_color", "emission_color"}
        for slot, file in textures.items():
            isColour = slot in colour
            isNormal = slot == "geometry_normal"
            type = Sdf.ValueTypeNames.Color3f if isColour else Sdf.ValueTypeNames.Vector3f if isNormal else Sdf.ValueTypeNames.Float
            image = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("image_" + slot))
            image.CreateIdAttr("ND_image_color3" if isColour else "ND_image_vector3" if isNormal else "ND_image_float")
            image.CreateInput("file", Sdf.ValueTypeNames.Asset).Set(file)
            image.CreateInput("uvtiling", Sdf.ValueTypeNames.Float2).Set(Gf.Vec2f(tiling, tiling))
            image.CreateOutput("out", type)
            source = image
            if isColour and slot in values:    # the input's value multiplies its texture
                multiply = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("multiply_" + slot))
                multiply.CreateIdAttr("ND_multiply_color3")
                multiply.CreateInput("in1", type).ConnectToSource(image.ConnectableAPI(), "out")
                multiply.CreateInput("in2", type).Set(Gf.Vec3f(*values[slot]))
                multiply.CreateOutput("out", type)
                source = multiply
            if isNormal:
                normalMap = UsdShade.Shader.Define(self.stage, material.GetPath().AppendChild("normalmap"))
                normalMap.CreateIdAttr("ND_normalmap_float")
                normalMap.CreateInput("in", Sdf.ValueTypeNames.Vector3f).ConnectToSource(image.ConnectableAPI(), "out")
                normalMap.CreateInput("scale", Sdf.ValueTypeNames.Float).Set(1.0)
                normalMap.CreateOutput("out", Sdf.ValueTypeNames.Vector3f)
                source = normalMap
            surface.CreateInput(slot, type).ConnectToSource(source.ConnectableAPI(), "out")
        for input, value in values.items():
            if input in textures:
                continue
            if isinstance(value, (list, tuple)):
                surface.CreateInput(input, Sdf.ValueTypeNames.Color3f).Set(Gf.Vec3f(*value))
            else:
                surface.CreateInput(input, Sdf.ValueTypeNames.Float).Set(value)


SAMPLE_MAPS = {"base_color": "BaseColor", "specular_roughness": "Roughness", "base_metalness": "Metallic",
               "geometry_normal": "NormalGL", "coat_weight": "CoatWeight", "coat_color": "CoatColor",
               "coat_roughness": "CoatRoughness", "fuzz_weight": "FuzzWeight", "fuzz_color": "FuzzColor",
               "fuzz_roughness": "FuzzRoughness"}


def flat_values(colour, roughness, metal):
    return {"base_color": list(srgb_to_linear(hex_colour(colour))), "specular_roughness": roughness, "base_metalness": metal}


def special_values(name, colour, roughness):
    """Glass, emissive windows and water: flat, with transmission or emission."""
    values = flat_values(colour, roughness if roughness is not None else 0.5, 0.0)
    if "emissive" in name:
        values.update({"emission_color": values["base_color"], "emission_luminance": 0.3})
    elif "glass" in name:
        values.update({"transmission_weight": 1.0})
    elif "water" in name:
        values.update({"transmission_weight": 0.6})
    return values


def add_preview(stage, prefabStage):
    """A sun and a camera looking at the prefab's bounds from above a corner."""
    bounds = UsdGeom.BBoxCache(Usd.TimeCode.Default(), [UsdGeom.Tokens.default_]).ComputeWorldBound(
        prefabStage.GetPseudoRoot()).ComputeAlignedRange()
    centre = (bounds.GetMin() + bounds.GetMax()) * 0.5
    radius = (bounds.GetMax() - bounds.GetMin()).GetLength() * 0.5
    up = Gf.Vec3d(0, 0, 1) if UsdGeom.GetStageUpAxis(prefabStage) == UsdGeom.Tokens.z else Gf.Vec3d(0, 1, 0)

    def looking(eye, target):
        return Gf.Matrix4d().SetLookAt(eye, target, up).GetInverse()

    def direction(azimuth, elevation):
        a, e = math.radians(azimuth), math.radians(elevation)
        horizontal = Gf.Vec3d(math.cos(a), math.sin(a), 0) if up[2] else Gf.Vec3d(math.cos(a), 0, math.sin(a))
        return horizontal * math.cos(e) + up * math.sin(e)

    UsdGeom.Xform.Define(stage, "/CalderaPreview")
    camera = UsdGeom.Camera.Define(stage, "/CalderaPreview/PreviewCamera")
    camera.AddTransformOp().Set(looking(centre + direction(225, 30) * radius * 1.6, centre))
    camera.CreateFocalLengthAttr(25.7)
    camera.CreateVerticalApertureAttr(24.0)
    camera.CreateHorizontalApertureAttr(42.67)
    camera.CreateClippingRangeAttr(Gf.Vec2f(radius * 0.01, radius * 10))

    sun = UsdLux.DistantLight.Define(stage, "/CalderaPreview/Sun")
    sun.AddTransformOp().Set(looking(direction(150, 40), Gf.Vec3d(0, 0, 0)))
    sun.CreateIntensityAttr(SUN_INTENSITY)
    sun.CreateAngleAttr(0.2725)


def main(mappingPath, prefabPath, outPath):
    mapping = read_mapping(mappingPath)
    sizes = read_sample_sizes()
    outDir = os.path.dirname(os.path.abspath(outPath))

    print("reading", prefabPath)
    prefab = Usd.Stage.Open(prefabPath)
    subsets, meshNames, metresPerUV = survey(prefab)
    print(f"  {len(subsets)} material names, {sum(len(v) for v in subsets.values())} subsets, {len(meshNames)} meshes")

    layer = Sdf.Layer.CreateNew(outPath)
    stage = Usd.Stage.Open(layer)
    UsdGeom.SetStageUpAxis(stage, UsdGeom.GetStageUpAxis(prefab))
    UsdGeom.SetStageMetersPerUnit(stage, UsdGeom.GetStageMetersPerUnit(prefab))
    if prefab.GetRootLayer().defaultPrim:
        layer.defaultPrim = prefab.GetRootLayer().defaultPrim
    writer = Writer(stage, outDir)
    UsdGeom.Scope.Define(stage, "/CalderaMaterials")

    skipped = set()
    counts = collections.Counter()
    bound = {}
    for name in sorted(subsets):
        slug, colour, roughness, metal = mapping.get(name, ("", "", None, None))
        if slug == "skip" or (not slug and flat_for(name) is None):
            skipped.add(name)
            counts["skip"] += 1
            continue
        path = Sdf.Path("/CalderaMaterials").AppendChild(name)    # subset names are prim names already
        if slug and slug != "-":
            textures = {slot: writer.texture(slug, map) for slot, map in SAMPLE_MAPS.items()}
            textures = {slot: file for slot, file in textures.items() if file}
            tiling = metresPerUV.get(name, sizes[slug]) / sizes[slug]
            values = {"base_color": writer.tint(slug, colour)} if colour else {}
            if "fuzz_weight" in textures and "fuzz_color" not in textures:
                values["fuzz_color"] = [1.0, 1.0, 1.0]
            writer.material(path, textures, values, tiling)
            counts["sample"] += 1
        elif slug == "-":
            writer.material(path, {}, special_values(name, colour, roughness), 1.0)
            counts["parameters"] += 1
        else:
            writer.material(path, {}, flat_values(*flat_for(name)), 1.0)
            counts["keywords"] += 1
        bound[name] = path
    print("  materials:", dict(counts))

    add_preview(stage, prefab)
    stage.GetRootLayer().Save()

    # bindings and visibility straight in the layer: tens of thousands of overs
    with Sdf.ChangeBlock():
        for name, path in bound.items():
            for subset in subsets[name]:
                spec = Sdf.CreatePrimInLayer(layer, subset)
                spec.SetInfo("apiSchemas", Sdf.TokenListOp.Create(prependedItems=["MaterialBindingAPI"]))
                binding = Sdf.RelationshipSpec(spec, "material:binding", custom=False)
                binding.targetPathList.explicitItems = [path]
        hidden = 0
        for mesh, names in meshNames.items():
            if all(n in skipped for n in names):
                spec = Sdf.CreatePrimInLayer(layer, mesh)
                Sdf.AttributeSpec(spec, "visibility", Sdf.ValueTypeNames.Token).default = UsdGeom.Tokens.invisible
                hidden += 1
    layer.subLayerPaths.append(os.path.relpath(os.path.abspath(prefabPath), outDir).replace("\\", "/"))
    layer.Save()
    print(f"  {sum(len(subsets[n]) for n in bound)} subsets bound, {hidden} meshes hidden -> {outPath}")


if __name__ == "__main__":
    main(*sys.argv[-3:])
