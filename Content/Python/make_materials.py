"""Builds the game's materials. Safe to run again: it replaces what it made before."""
import unreal

DIR = "/Game/Materials"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty


def new_material(name):
    path = f"{DIR}/{name}"
    if eal.does_asset_exist(path):
        material = eal.load_asset(path)
        mel.delete_all_material_expressions(material)
        return material
    return tools.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())


def node(material, cls, x, y, **props):
    n = mel.create_material_expression(material, cls, x, y)
    for key, value in props.items():
        n.set_editor_property(key, value)
    return n


def link(a, b, pin, out=""):
    assert mel.connect_material_expressions(a, out, b, pin), f"cannot connect to {pin}"


def out(a, prop, pin=""):
    assert mel.connect_material_property(a, pin, prop), f"cannot connect {prop}"


def finish(material):
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    unreal.log(f"SCRAP material ready: {material.get_name()}")


def surface(material, color, glow):
    """Matte painted metal; glow adds light of the same colour."""
    out(color, P.MP_BASE_COLOR)
    out(node(material, unreal.MaterialExpressionConstant, -300, 200, r=0.62), P.MP_ROUGHNESS)
    lit = node(material, unreal.MaterialExpressionMultiply, -300, 350)
    link(color, lit, "A")
    link(glow, lit, "B")
    out(lit, P.MP_EMISSIVE_COLOR)


m = new_material("M_Scrap")
color = node(m, unreal.MaterialExpressionVectorParameter, -700, 0, parameter_name="Color", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
surface(m, color, node(m, unreal.MaterialExpressionScalarParameter, -700, 350, parameter_name="Glow", default_value=0.0))
finish(m)

m = new_material("M_ScrapInstanced")
m.set_editor_property("used_with_instanced_static_meshes", True)
color = node(m, unreal.MaterialExpressionPerInstanceCustomData3Vector, -700, 0, data_index=0, const_default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
surface(m, color, node(m, unreal.MaterialExpressionPerInstanceCustomData, -700, 350, data_index=3, const_default_value=0.0))
finish(m)


def custom(material, code, inputs):
    n = node(material, unreal.MaterialExpressionCustom, -400, 0, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    n.set_editor_property("inputs", pins)
    for name, source in inputs.items():
        link(source, n, name)
    return n


m = new_material("M_ScrapFloor")
floor = custom(m, """
float2 p = WorldPos.xy / 200.0;
float2 cell = floor(p);
float2 f = abs(frac(p) - 0.5);
float n = frac(sin(dot(cell, float2(12.9898, 78.233))) * 43758.5453);
float seam = smoothstep(0.485, 0.497, max(f.x, f.y));
float rivet = 1.0 - smoothstep(0.018, 0.028, length(f - 0.43));
float3 c = Color * lerp(0.75, 1.2, n);
c = lerp(c, Color * 0.25, seam);
c += rivet * 0.10;
float2 big = abs(frac(WorldPos.xy / 1000.0) - 0.5);
c = lerp(c, float3(0.55, 0.26, 0.03), 0.35 * smoothstep(0.494, 0.497, max(big.x, big.y)));
return c;
""", {
    "WorldPos": node(m, unreal.MaterialExpressionWorldPosition, -800, 0),
    "Color": node(m, unreal.MaterialExpressionVectorParameter, -800, 200, parameter_name="Color", default_value=unreal.LinearColor(0.2, 0.17, 0.15, 1)),
})
out(floor, P.MP_BASE_COLOR)
out(node(m, unreal.MaterialExpressionConstant, -300, 200, r=0.8), P.MP_ROUGHNESS)
finish(m)

m = new_material("M_ScrapSky")
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)
sky = custom(m, """
float h = saturate(normalize(WorldPos).z * 1.6);
float3 low = float3(1.0, 0.42, 0.16), mid = float3(0.42, 0.16, 0.17), top = float3(0.05, 0.06, 0.13);
float3 c = lerp(low, mid, smoothstep(0.0, 0.35, h));
return lerp(c, top, smoothstep(0.3, 1.0, h)) * 0.8;
""", {"WorldPos": node(m, unreal.MaterialExpressionWorldPosition, -800, 0)})
out(sky, P.MP_EMISSIVE_COLOR)
finish(m)
unreal.log("SCRAP all materials done")
