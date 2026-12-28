"""Renders pictures of the models.
    blender -b --factory-startup -P Art/render.py -- sheet <file.png> <columns> <name> [name ...]
    blender -b --factory-startup -P Art/render.py -- icons <folder>     pictures for the shop, menus and title
"""
import configparser
import math
import os
import re
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Matrix, Vector
from kit import *
from models import MODELS, SIDES

args = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "BLENDER_EEVEE"
scene.render.film_transparent = True
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.view_settings.view_transform = "Standard"
scene.eevee.taa_render_samples = 32


def material():
    """The same rules as the game's M_ScrapModel, for Blender."""
    mat = bpy.data.materials.new("Model")
    mat.use_nodes = True
    t = mat.node_tree
    t.nodes.clear()
    new, link = t.nodes.new, t.links.new

    def attr(name, kind):
        n = new("ShaderNodeAttribute")
        n.attribute_name, n.attribute_type = name, kind
        return n

    def math2(op, a, b):
        n = new("ShaderNodeVectorMath")
        n.operation = op
        link(a, n.inputs[0])
        link(b, n.inputs[1])
        return n.outputs[0]

    def mix(f, a, b):
        n = new("ShaderNodeMix")
        n.data_type = "RGBA"
        link(f, n.inputs[0])
        link(a, n.inputs[6])
        link(b, n.inputs[7])
        return n.outputs[2]

    col = attr("Col", "GEOMETRY").outputs["Vector"]
    base = math2("MULTIPLY", col, col)
    uv = []
    for name in ("UV0", "UV1"):
        s = new("ShaderNodeSeparateXYZ")
        link(attr(name, "GEOMETRY").outputs["Vector"], s.inputs[0])
        uv.append(s)
    c = mix(uv[0].outputs[0], base, math2("MULTIPLY", base, attr("paint", "OBJECT").outputs["Vector"]))
    c = mix(uv[1].outputs[0], c, math2("MULTIPLY", c, attr("accent", "OBJECT").outputs["Vector"]))
    b = new("ShaderNodeBsdfPrincipled")
    link(c, b.inputs["Base Color"])
    link(c, b.inputs["Emission Color"])
    glow = new("ShaderNodeMath")
    glow.operation = "MULTIPLY"
    glow.inputs[1].default_value = 2.2
    link(uv[0].outputs[1], glow.inputs[0])
    link(glow.outputs[0], b.inputs["Emission Strength"])
    link(uv[1].outputs[1], b.inputs["Metallic"])
    b.inputs["Roughness"].default_value = 0.5
    o = new("ShaderNodeOutputMaterial")
    link(b.outputs[0], o.inputs[0])
    return mat


MAT = material()
cache = {}


def place(name, paint=(0.5, 0.5, 0.5), accent=(1, 0.75, 0.2), at=(0, 0, 0), rot=None, scale=1.0):
    """Adds a model to the scene, using the game's axes and centimetres."""
    if name not in cache:
        fn, ground, ao = MODELS[name]
        m = Model(name, ground, ao)
        fn(m)
        obj = m.build()
        obj.data.materials.append(MAT)
        cache[name] = obj.data
        bpy.data.objects.remove(obj)
    obj = bpy.data.objects.new(name, cache[name])
    scene.collection.objects.link(obj)
    flip = Matrix.Diagonal((1, -1, 1, 1))
    obj.matrix_world = flip @ (Matrix.Translation(Vector(at) * 0.01) @ turn(rot) @ Matrix.Scale(scale, 4)) @ flip
    obj["paint"], obj["accent"] = list(paint), list(accent)
    return obj


def clear():
    for o in list(scene.objects):
        if o.type == "MESH":
            bpy.data.objects.remove(o)


def light(name, rot, power, color):
    data = bpy.data.lights.new(name, "SUN")
    data.energy, data.color, data.angle = power, color, 0.2
    o = bpy.data.objects.new(name, data)
    o.rotation_euler = [math.radians(a) for a in rot]
    scene.collection.objects.link(o)


light("Key", (46, 0, 60), 3.6, (1, 0.90, 0.78))
light("Rim", (-58, 0, 20), 2.6, (0.55, 0.75, 1))
light("Fill", (70, 0, 130), 0.9, (0.8, 0.8, 1))
world = bpy.data.worlds.new("W")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.32, 0.36, 0.45, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.7
scene.world = world
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
scene.collection.objects.link(cam)
scene.camera = cam
cam.data.type = "ORTHO"


def shoot(path, width, height, yaw=35, pitch=22, margin=1.08):
    """Frames everything in the scene. Yaw 0 looks the model in the face."""
    bpy.context.view_layer.update()
    a, p = math.radians(yaw), math.radians(pitch)
    back = Vector((math.cos(a) * math.cos(p), -math.sin(a) * math.cos(p), math.sin(p)))
    q = back.to_track_quat("Z", "Y").to_matrix()
    pts = [q.transposed() @ (o.matrix_world @ v.co) for o in scene.objects if o.type == "MESH" for v in o.data.vertices]
    lo = Vector([min(v[i] for v in pts) for i in range(3)])
    hi = Vector([max(v[i] for v in pts) for i in range(3)])
    mid = (lo + hi) / 2
    cam.matrix_world = Matrix.Translation(q @ Vector((mid.x, mid.y, hi.z + 5))) @ q.to_4x4()
    cam.data.clip_end = 1000
    w, h = hi.x - lo.x, hi.y - lo.y
    scene.render.resolution_x, scene.render.resolution_y = width, height
    # Blender measures ortho_scale along the longer side.
    cam.data.ortho_scale = margin * (max(w, h * width / height) if width >= height else max(h, w * height / width))
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def character(name, shell, trim, accent=(0.5, 0.95, 1.0)):
    """Built the way ScrapPlayer.cpp draws it. The heart glows on its own, so only eyes and trim take colours."""
    place("BotBody", shell, trim)
    for s in SIDES:
        place("BotFoot", shell, trim, at=(s * 7, s * 17, 30))
    place("Char_" + name, shell, trim)


def rows(section):
    text = open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Config", "DefaultGame.ini"), encoding="utf-8").read()
    for line in re.findall(rf"^\+{section}=\((.*)\)$", text, re.M):
        yield line


def field(line, key):
    m = re.search(rf'\b{key}=(?:"([^"]*)"|\(R=([\d.]+),G=([\d.]+),B=([\d.]+)|([^,()]+))', line)
    return m[1] if m[1] is not None else tuple(float(x) for x in m.groups()[1:4]) if m[2] else m[5]


def gun(shape, color):
    place("Gun_" + shape, color, color)
    if shape == "Saw":
        place("SawBlade", color, color, at=(18, 0, 5))
    if shape == "Fist":
        place("FistHead", color, color, at=(18, 0, 0))


if args[0] == "sheet":
    out, cols, names = args[1], int(args[2]), args[3:]
    tmp = out + ".tiles"
    os.makedirs(tmp, exist_ok=True)
    for i, name in enumerate(names):
        clear()
        if name.startswith("Char_"):
            line = next(l for l in rows("Characters") if field(l, "Id") == name[5:])
            character(name[5:], field(line, "Shell"), field(line, "Trim"))
        elif name.startswith("Gun_"):
            line = next(l for l in rows("Weapons") if field(l, "Shape") == name[4:])
            gun(name[4:], field(line, "Color"))
        else:
            place(name, (0.62, 0.13, 0.05))
        shoot(os.path.join(tmp, f"{i:02d}.png"), 320, 320)
else:
    folder = args[1]
    os.makedirs(folder, exist_ok=True)
    for line in rows("Characters"):
        clear()
        character(field(line, "Id"), field(line, "Shell"), field(line, "Trim"))
        shoot(os.path.join(folder, f"T_Char_{field(line, 'Id')}.png"), 256, 256, yaw=28, pitch=12)
    for line in rows("Weapons"):
        clear()
        gun(field(line, "Shape"), field(line, "Color"))
        shoot(os.path.join(folder, f"T_Gun_{field(line, 'Id')}.png"), 256, 160, yaw=68, pitch=20)
    for name in MODELS:
        if name.startswith("Stat_"):
            clear()
            place(name)
            shoot(os.path.join(folder, f"T_{name}.png"), 160, 160, yaw=24, pitch=14)
    # The title: thick metal letters with the scrap heart behind them.
    clear()
    font = bpy.data.fonts.load(args[2])
    def words(text, x, z, size, depth, paint, back=0.0):
        curve = bpy.data.curves.new(text, "FONT")
        curve.body, curve.font, curve.size, curve.extrude = text, font, size, depth
        curve.bevel_depth, curve.bevel_resolution, curve.offset = 0.012, 2, back
        curve.align_x = "CENTER"
        curve.space_character = 1.04
        o = bpy.data.objects.new(text, curve)
        scene.collection.objects.link(o)
        o.rotation_euler = (math.pi / 2, 0, math.pi / 2)
        o.location = (x, 0, z)
        mat = bpy.data.materials.new(text)
        mat.use_nodes = True
        b = mat.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (*paint, 1)
        b.inputs["Metallic"].default_value = 0.35
        b.inputs["Roughness"].default_value = 0.38
        curve.materials.append(mat)
        return o
    front = words("SCRAPHEART", 0.10, 0.0, 1.0, 0.07, (1.0, 0.24, 0.02))
    shadow = words("SCRAPHEART", -0.06, 0.0, 1.0, 0.10, (0.05, 0.05, 0.06), 0.035)
    for o in (front, shadow):
        bpy.context.view_layer.update()
        dep = bpy.context.evaluated_depsgraph_get()
        mesh = bpy.data.meshes.new_from_object(o.evaluated_get(dep))
        for v in mesh.vertices:  # sharp letter tips grow spikes when thickened; shave them off
            v.co.y = min(v.co.y, 0.711 + (0.012 if o is front else 0.047))
        solid = bpy.data.objects.new("Solid", mesh)
        solid.matrix_world = o.matrix_world
        scene.collection.objects.link(solid)
        bpy.data.objects.remove(o)
    shoot(os.path.join(folder, "T_Title.png"), 1400, 260, yaw=0, pitch=8, margin=1.02)
print("RENDER done")
