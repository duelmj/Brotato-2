"""Run by Tools/Models.ps1:  blender -b --factory-startup -P Art/export.py -- <output folder> [name name ...]"""
import os
import sys
import time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from kit import Model
from models import MODELS
for extra in ("fire", "nuke", "arms"):
    if os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), extra + ".py")):
        __import__(extra)

args = sys.argv[sys.argv.index("--") + 1:]
out, only = args[0], args[1:]
os.makedirs(out, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
total = 0
for name, (fn, ground, ao) in MODELS.items():
    if (only and name not in only) or name.startswith(("Stat_", "Item_", "Lock_")):
        continue
    t = time.time()
    m = Model(name, ground, ao)
    fn(m)
    obj = m.build()
    tris = sum(len(f) - 2 for f in m.faces)
    total += tris
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=os.path.join(out, f"SM_{name}.fbx"), use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="OFF", colors_type="LINEAR", use_mesh_modifiers=False, add_leaf_bones=False,
                             bake_anim=False, axis_forward="-Z", axis_up="Y", apply_scale_options="FBX_SCALE_NONE")
    print(f"MODEL {name}: {tris} triangles, {time.time() - t:.1f} s")
print(f"MODEL total {total} triangles")
