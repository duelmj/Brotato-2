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


NOISE = """
struct FNoise
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Value(float2 p)
	{
		float2 i = floor(p), f = frac(p);
		f = f * f * (3 - 2 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
	}
	float Clouds(float2 p) { return Value(p) * 0.55 + Value(p * 2.13 + 7.7) * 0.3 + Value(p * 4.31 + 3.1) * 0.15; }
} N;
"""

m = new_material("M_ScrapFloor")
floor = custom(m, NOISE + """
float2 w = WorldPos.xy;
float2 p = w / 200.0;
float2 cell = floor(p), g = abs(frac(p) - 0.5);
float n = N.Hash(cell);
float grime = N.Clouds(w / 330.0), fine = N.Value(w / 9.0);
float edge = max(g.x, g.y);
float seam = smoothstep(0.486, 0.495, edge);
float lip = smoothstep(0.470, 0.482, edge) * (1 - seam);
float rivet = 1.0 - smoothstep(0.016, 0.024, length(g - 0.44));
// Every fifth plate or so is a tread plate with raised diagonal bars.
float2 t = float2(w.x + w.y, w.x - w.y) / 34.0;
float bars = step(0.72, frac(t.x)) * step(0.25, frac(t.y)) * step(0.80, N.Hash(cell + 9.1));
float3 c = Color * lerp(0.78, 1.18, n) * lerp(0.62, 1.22, grime) * lerp(0.93, 1.05, fine);
c = lerp(c, float3(0.21, 0.072, 0.022), 0.75 * smoothstep(0.60, 0.76, N.Clouds(w / 210.0 + 40.0)));
c += bars * 0.035 + lip * 0.030 + rivet * 0.085;
c = lerp(c, Color * 0.22, seam);
c *= 1 - 0.72 * smoothstep(0.70, 0.80, N.Clouds(w / 270.0 + 90.0));
// Worn paint: a grid of guide lines and a big ring in the middle of the yard.
float worn = smoothstep(0.30, 0.55, N.Clouds(w / 60.0 + 11.0));
float2 big = abs(frac(w / 1000.0) - 0.5);
float r = length(w), a = atan2(w.y, w.x);
float paint = smoothstep(0.493, 0.496, max(big.x, big.y)) * 0.55;
c = lerp(c, float3(0.50, 0.23, 0.025), paint * worn);
float band = step(455, r) * step(r, 515);
float stripe = step(0.5, frac(a * 12 / 6.28318 * 2 + r / 160.0));
c = lerp(c, lerp(float3(0.02, 0.02, 0.022), float3(0.60, 0.29, 0.02), stripe), band * worn * 0.8);
return c;
""", {
    "WorldPos": node(m, unreal.MaterialExpressionWorldPosition, -800, 0),
    "Color": node(m, unreal.MaterialExpressionVectorParameter, -800, 200, parameter_name="Color", default_value=unreal.LinearColor(0.2, 0.17, 0.15, 1)),
})
out(floor, P.MP_BASE_COLOR)
out(node(m, unreal.MaterialExpressionConstant, -300, 200, r=0.72), P.MP_ROUGHNESS)
finish(m)

m = new_material("M_ScrapSky")
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)
sky = custom(m, NOISE + """
float3 d = normalize(WorldPos);
float h = saturate(d.z * 1.6);
float3 low = float3(1.0, 0.40, 0.14), mid = float3(0.40, 0.15, 0.17), top = float3(0.045, 0.055, 0.13);
float3 c = lerp(low, mid, smoothstep(0.0, 0.35, h));
c = lerp(c, top, smoothstep(0.3, 1.0, h)) * 0.8;
// Drifting smog, lit from below, and a hazy sun low over the yard.
float2 flat = d.xy / (d.z + 0.16);
float smog = smoothstep(0.42, 0.80, N.Clouds(flat * float2(1.1, 2.6) + Time * 0.006)) * smoothstep(0.015, 0.14, d.z);
c = lerp(c, lerp(float3(0.85, 0.30, 0.12), float3(0.16, 0.09, 0.14), smoothstep(0.02, 0.5, d.z)), smog * 0.65);
float sun = saturate(dot(d, normalize(float3(-0.80, -0.57, 0.19))));
c += float3(1.0, 0.45, 0.14) * (pow(sun, 9) * 0.28 + pow(sun, 90) * 0.5) + float3(1, 0.8, 0.5) * smoothstep(0.9975, 0.9983, sun) * 1.6;
return c;
""", {
    "WorldPos": node(m, unreal.MaterialExpressionWorldPosition, -800, 0),
    "Time": node(m, unreal.MaterialExpressionTime, -800, 200),
})
out(sky, P.MP_EMISSIVE_COLOR)
finish(m)


# --- Blender models. See Art/kit.py for what the colour and UV channels mean.
# Per copy: 0-2 paint colour, 3 flash (above 0 white, below 0 green), 4-6 accent colour, 7 glow.
def data3(material, index, y, default):
    return node(material, unreal.MaterialExpressionPerInstanceCustomData3Vector, -900, y, data_index=index, const_default_value=default)


def data1(material, index, y, default):
    return node(material, unreal.MaterialExpressionPerInstanceCustomData, -900, y, data_index=index, const_default_value=default)


m = new_material("M_ScrapModel")
m.set_editor_property("used_with_instanced_static_meshes", True)
paint, flash = data3(m, 0, 0, unreal.LinearColor(0.5, 0.5, 0.5, 1)), data1(m, 3, 150, 0.0)
accent, glow = data3(m, 4, 300, unreal.LinearColor(1, 0.75, 0.1, 1)), data1(m, 7, 450, 1.5)
vertex = node(m, unreal.MaterialExpressionVertexColor, -900, 600)
uv0 = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 750, coordinate_index=0)
uv1 = node(m, unreal.MaterialExpressionTextureCoordinate, -900, 850, coordinate_index=1)
base = custom(m, """
float3 c = VC * VC;
c *= lerp(1, Paint * 1.25, saturate(UV0.x));
c *= lerp(1, Accent * 1.25, saturate(UV1.x));
return lerp(c, Flash > 0 ? float3(1, 1, 1) : float3(0.1, 1, 0.25), saturate(abs(Flash)));
""", {"VC": vertex, "Paint": paint, "Accent": accent, "Flash": flash, "UV0": uv0, "UV1": uv1})
out(base, P.MP_BASE_COLOR)
out(custom(m, """
float rim = pow(1 - saturate(dot(Normal, View)), 3);
return Base * (saturate(1 - UV0.y) * Glow + abs(Flash) * 0.8 + rim * 0.35);
""", {"Base": base, "UV0": uv0, "Glow": glow, "Flash": flash,
      "Normal": node(m, unreal.MaterialExpressionPixelNormalWS, -900, 950), "View": node(m, unreal.MaterialExpressionCameraVectorWS, -900, 1050)}), P.MP_EMISSIVE_COLOR)


def scalar(material, code, inputs):
    n = custom(material, code, inputs)
    n.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    return n


out(scalar(m, "return lerp(0.62, 0.36, saturate(1 - UV1.y));", {"UV1": uv1}), P.MP_ROUGHNESS)
out(scalar(m, "return saturate(1 - UV1.y) * 0.45;", {"UV1": uv1}), P.MP_METALLIC)
finish(m)

# --- Flat pictures for light and marks on the ground.
# Per copy: 0-2 colour, 3 strength, 4 kind, 5 progress from 0 to 1.
SPRITE = """
float2 p = UV * 2 - 1;
float r = length(p), a = atan2(p.y, p.x);
int kind = (int)round(Kind);
float s = 0;
if (kind == 0) s = pow(saturate(1 - r), 2.2);                                              // soft glow
else if (kind == 1) s = smoothstep(0.72, 0.92, r) * (1 - smoothstep(0.93, 1.0, r));       // expanding ring
else if (kind == 2) s = pow(saturate(1 - r), 3) + saturate(1 - r) * pow(abs(cos(a * 2 + Progress * 6.28)), 14);  // star
else if (kind == 3) s = (1 - smoothstep(0.55, 1.0, r + 0.12 * sin(a * 7 + Progress * 40) + 0.07 * sin(a * 13)));  // scorch mark
else if (kind == 4)                                                                       // danger circle that fills up
{
	float rim = smoothstep(0.90, 0.92, r) * (1 - smoothstep(0.985, 1.0, r));
	float stripes = step(0.5, frac((UV.x + UV.y) * 7 - Progress * 1.5)) * 0.22;
	s = rim + (r < Progress ? 0.55 : 0.16 + stripes) * step(r, 0.92);
}
else if (kind == 5)                                                                       // target: something is about to drop in
{
	float turn = a + Progress * 2.5;
	float arcs = step(0.35, frac(turn * 4 / 6.28318)) * smoothstep(0.72, 0.75, r) * (1 - smoothstep(0.86, 0.89, r));
	float inner = smoothstep(0.03, 0.0, abs(r - 0.66 * (1 - Progress))) ;
	s = arcs + inner + 0.18 * step(r, 0.72);
}
return saturate(s) * Strength;
"""
for name, blend in (("M_ScrapLight", unreal.BlendMode.BLEND_ADDITIVE), ("M_ScrapMark", unreal.BlendMode.BLEND_TRANSLUCENT)):
    m = new_material(name)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", blend)
    m.set_editor_property("two_sided", True)
    tint = data3(m, 0, 0, unreal.LinearColor(1, 1, 1, 1))
    shape = scalar(m, SPRITE, {
        "UV": node(m, unreal.MaterialExpressionTextureCoordinate, -900, 600),
        "Strength": data1(m, 3, 150, 1.0), "Kind": data1(m, 4, 300, 0.0), "Progress": data1(m, 5, 450, 0.0)})
    if blend == unreal.BlendMode.BLEND_ADDITIVE:
        lit = node(m, unreal.MaterialExpressionMultiply, -200, 0)
        link(tint, lit, "A")
        link(shape, lit, "B")
        out(lit, P.MP_EMISSIVE_COLOR)
    else:
        out(tint, P.MP_EMISSIVE_COLOR)
        out(shape, P.MP_OPACITY)
    finish(m)
unreal.log("SCRAP all materials done")
