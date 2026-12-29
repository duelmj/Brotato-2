"""Brings the models, pictures and sounds made by the Art folder into the game. Safe to run again.
Reads Saved/Models, Saved/Pictures and Saved/Sounds. Run by Tools/Art.ps1."""
import glob
import os
import unreal

SAVED = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def task(path, folder, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path = path, folder
    t.automated, t.replace_existing, t.save = True, True, False
    if options:
        t.options = options
    return t


ONLY = os.environ.get("SCRAP_ONLY", "").split()
NAMES = os.environ.get("SCRAP_NAMES", "").split()  # only these assets, such as SM_Wheel


def bring(pattern, folder, options=None):
    if ONLY and folder.split("/")[-1] not in ONLY:
        return []
    files = sorted(glob.glob(os.path.join(SAVED, pattern)))
    if NAMES:
        files = [f for f in files if os.path.splitext(os.path.basename(f))[0] in NAMES]
    tools.import_asset_tasks([task(f, folder, options) for f in files])
    found = []
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        asset = eal.load_asset(f"{folder}/{name}") if eal.does_asset_exist(f"{folder}/{name}") else None
        if asset is None:
            unreal.log_error(f"SCRAP {name} did not import")
        else:
            found.append(asset)
    unreal.log(f"SCRAP {folder}: {len(found)} of {len(files)} imported")
    return found


ui = unreal.FbxImportUI()
ui.import_mesh, ui.import_as_skeletal, ui.import_materials, ui.import_textures, ui.import_animations = True, False, False, False, False
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
d = ui.static_mesh_import_data
d.set_editor_property("combine_meshes", True)
d.set_editor_property("auto_generate_collision", False)
d.set_editor_property("generate_lightmap_u_vs", False)
d.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
d.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
material = eal.load_asset("/Game/Materials/M_ScrapModel")
for mesh in bring("Models/*.fbx", "/Game/Models", ui):
    mesh.set_material(0, material)
    b = mesh.get_bounding_box()
    unreal.log(f"SCRAP mesh {mesh.get_name()} min=({b.min.x:.0f},{b.min.y:.0f},{b.min.z:.0f}) max=({b.max.x:.0f},{b.max.y:.0f},{b.max.z:.0f}) "
               f"materials={len(mesh.static_materials)}")
    eal.save_loaded_asset(mesh)

for picture in bring("Pictures/*.png", "/Game/Pictures"):
    picture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    picture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    picture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    eal.save_loaded_asset(picture)

for sound in bring("Sounds/*.wav", "/Game/Sounds"):
    sound.set_editor_property("looping", sound.get_name().startswith("Music_"))
    eal.save_loaded_asset(sound)
unreal.log("SCRAP art import done")
