"""PBR materials and the textures they use. Everything is generated, nothing is loaded from disk."""
import os

import bpy
import numpy as np

from geometry import materials


def srgb(hexColor):
    c = np.array([int(hexColor[i:i + 2], 16) / 255 for i in (0, 2, 4)])
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def save_image(name, pixels, folder, isColor=True):
    """pixels: rows from bottom to top, RGB in 0..1, already display-encoded."""
    h, w = pixels.shape[:2]
    image = bpy.data.images.new(name, w, h, alpha=False)
    image.colorspace_settings.name = 'sRGB' if isColor else 'Non-Color'
    rgba = np.ones((h, w, 4), np.float32)
    rgba[..., :3] = pixels
    image.pixels.foreach_set(rgba.ravel())
    image.filepath_raw = os.path.join(folder, name + ".png")
    image.file_format = 'PNG'
    image.save()
    return image


def normal_map(height, strengthU, strengthV=None):
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strengthU
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * (strengthV or strengthU)
    n = np.dstack([-dx, -dy, np.ones_like(height)])
    return n / np.linalg.norm(n, axis=2, keepdims=True) * 0.5 + 0.5


def carbon_weave(size=512, tows=4):
    """2x2 twill: warp shows where (column - row) mod 4 < 2."""
    v, u = np.mgrid[0:size, 0:size] / size * tows
    warp = (np.floor(u) - np.floor(v)) % 4 < 2
    across = np.where(warp, u % 1, v % 1) - 0.5
    crown = np.sqrt(np.clip(1 - (across * 1.9) ** 2, 0, 1))
    fibres = np.sin(np.where(warp, u, v) * 2 * np.pi * 14) * 0.5 + 0.5
    shade = np.where(warp, 0.23, 0.135) * (0.55 + 0.45 * crown) + fibres * 0.012
    return np.dstack([shade, shade, shade * 1.03]), normal_map(crown, 3.0)


def grain(size=512, seed=7):
    """Tileable moulded-nylon grain."""
    rng = np.random.default_rng(seed)
    noise = np.fft.fft2(rng.standard_normal((size, size)))
    f = np.hypot(np.fft.fftfreq(size)[:, None], np.fft.fftfreq(size)[None]) * size
    band = np.exp(-((f - 60) / 40) ** 2)
    h = np.fft.ifft2(noise * band).real
    return normal_map(h / np.abs(h).max(), 1.1)


def add(name, color=None, metallic=0.0, roughness=0.5, colorMap=None, normalMap=None, normalStrength=1.0,
        coat=0.0, alpha=1.0, ior=1.5):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    bsdf = nodes["Principled BSDF"]
    if color:
        bsdf.inputs["Base Color"].default_value = (*srgb(color), 1)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["IOR"].default_value = ior
    bsdf.inputs["Coat Weight"].default_value = coat
    bsdf.inputs["Coat Roughness"].default_value = 0.04
    bsdf.inputs["Alpha"].default_value = alpha
    if alpha < 1:
        m.surface_render_method = 'BLENDED'
    if colorMap:
        t = nodes.new("ShaderNodeTexImage")
        t.image = colorMap
        links.new(t.outputs["Color"], bsdf.inputs["Base Color"])
    if normalMap:
        t = nodes.new("ShaderNodeTexImage")
        t.image = normalMap
        n = nodes.new("ShaderNodeNormalMap")
        n.inputs["Strength"].default_value = normalStrength
        links.new(t.outputs["Color"], n.inputs["Color"])
        links.new(n.outputs["Normal"], bsdf.inputs["Normal"])
    materials[name] = m


def add_tread(name, height, pixelU, pixelV):
    """height and pixel sizes in mm."""
    normals = save_image(name.lower() + "_normal", normal_map(height, .5 / pixelU, .5 / pixelV), textureFolder, isColor=False)
    add(name, "161616", roughness=0.85, normalMap=normals)


def create(folder, finishes):
    """finishes: name -> the values a car changes, such as the colour of its anodized parts."""
    global textureFolder
    textureFolder = folder

    def finish(name, color=None, **values):
        add(name, **{"color": color, **values, **finishes.get(name, {})})

    weave, weaveNormal = carbon_weave()
    carbon = save_image("carbon_color", weave, folder)
    carbonNormal = save_image("carbon_normal", weaveNormal, folder, isColor=False)
    grainNormal = save_image("grain_normal", grain(), folder, isColor=False)

    finish("NylonBlack", "1b1b1c", roughness=0.55, normalMap=grainNormal, normalStrength=0.35)
    finish("NylonLinks", "4b4c4e", roughness=0.5, normalMap=grainNormal, normalStrength=0.3)
    finish("CarbonFibre", roughness=0.38, colorMap=carbon, normalMap=carbonNormal, normalStrength=0.4, coat=0.3)
    finish("Anodized", "0a7fd0", metallic=1, roughness=0.27)
    finish("BearingSeal", "0a7fd0", metallic=1, roughness=0.27)
    finish("PaintBlue", "103c9c", metallic=0.45, roughness=0.3, coat=0.6)
    finish("Aluminium", "c9cacb", metallic=1, roughness=0.3)
    finish("ChassisHardAnodized", "9a8467", metallic=0.85, roughness=0.42)
    finish("ShockBody", "c9cacb", metallic=1, roughness=0.3)
    finish("Steel", "c4c0b8", metallic=1, roughness=0.2)
    finish("SteelBlack", "232324", metallic=0.7, roughness=0.38)
    finish("ShockSpring", "232324", metallic=0.7, roughness=0.38)
    finish("SpringGreen", "1f8f78", roughness=0.4)
    finish("ShockShaft", "d9a441", metallic=1, roughness=0.2)
    finish("Rubber", "161616", roughness=0.85, normalMap=grainNormal, normalStrength=0.5)
    finish("WheelWhite", "eeeeec", roughness=0.35)
    finish("NylonWhite", "dcdcd6", roughness=0.45)
    finish("ElectronicsBlack", "0e0e0f", roughness=0.3)
    finish("LabelWhite", "f0f0f0", roughness=0.4)
    finish("LabelBlack", "0a0a0a", roughness=0.35)
    finish("LabelBlue", "1c9ad6", roughness=0.35)
    finish("LabelRed", "d0202a", roughness=0.35)
    finish("SlipperPad", "c9762a", roughness=0.7)
    finish("Gold", "e0b050", metallic=1, roughness=0.25)
    finish("LexanClear", "d3dae0", roughness=0.06, alpha=0.42, ior=1.58)
