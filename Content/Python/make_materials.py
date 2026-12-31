"""Builds the game's materials. Safe to run again: it replaces what it made before."""
import math
import os
import struct
import zlib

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


def custom(material, code, inputs, more=None):
    """more: further results the code writes, as name: number of values."""
    n = node(material, unreal.MaterialExpressionCustom, -400, 0, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    if more:
        outs = []
        for name, size in more.items():
            o = unreal.CustomOutput()
            o.set_editor_property("output_name", name)
            o.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1 if size == 1 else unreal.CustomMaterialOutputType.CMOT_FLOAT3)
            outs.append(o)
        n.set_editor_property("additional_outputs", outs)
    pins = []
    if code.startswith(NOISE):
        inputs = {**inputs, "Lattice": node(material, unreal.MaterialExpressionTextureObject, -800, -200, texture=LATTICE,
                                            sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)}
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    n.set_editor_property("inputs", pins)
    for name, source in inputs.items():
        link(source, n, name)
    return n


def make_lattice():
    """A small picture of random numbers. Looking one up is far cheaper than four sines for every speck of dirt on every pixel."""
    size = 256
    rows = bytearray()
    for y in range(size):
        rows.append(0)
        for x in range(size):
            # The same numbers FNoise.Hash gives, centred on the middle of the map.
            v = math.sin((x - size * (x >= size // 2)) * 127.1 + (y - size * (y >= size // 2)) * 311.7) * 43758.5453
            rows += struct.pack(">H", int((v - math.floor(v)) * 65535))
    path = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "T_Lattice.png")
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 16, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(rows))) + chunk(b"IEND", b""))
    task = unreal.AssetImportTask()
    for key, value in {"filename": path, "destination_path": DIR, "destination_name": "T_Lattice", "automated": True, "replace_existing": True, "save": False}.items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    texture = eal.load_asset(f"{DIR}/T_Lattice")
    for key, value in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_GRAYSCALE, "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                       "filter": unreal.TextureFilter.TF_BILINEAR, "never_stream": True}.items():
        texture.set_editor_property(key, value)
    eal.save_loaded_asset(texture)
    return texture


LATTICE = make_lattice()
NOISE = """
struct FNoise
{
	Texture2D Map;
	SamplerState Smooth;
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float Value(float2 p)
	{
		float2 i = floor(p), f = frac(p);
		f = f * f * (3 - 2 * f);
		return Map.SampleLevel(Smooth, (i + f + 0.5) / 256.0, 0).r;
	}
	float Clouds(float2 p) { return Value(p) * 0.55 + Value(p * 2.13 + 7.7) * 0.3 + Value(p * 4.31 + 3.1) * 0.15; }
} N;
N.Map = Lattice;
N.Smooth = LatticeSampler;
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
float oil = smoothstep(0.70, 0.80, N.Clouds(w / 270.0 + 90.0));
Rough = lerp(lerp(0.80, 0.52, saturate(bars + rivet + 0.7 * n * grime)), 0.16, oil);
return c;
""", {
    "WorldPos": node(m, unreal.MaterialExpressionWorldPosition, -800, 0),
    "Color": node(m, unreal.MaterialExpressionVectorParameter, -800, 200, parameter_name="Color", default_value=unreal.LinearColor(0.2, 0.17, 0.15, 1)),
}, {"Rough": 1})
out(floor, P.MP_BASE_COLOR, "return")
out(floor, P.MP_ROUGHNESS, "Rough")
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
return Base * (saturate(1 - UV0.y) * Glow + abs(Flash) * 0.8 + rim * 0.55) + rim * float3(0.050, 0.060, 0.085);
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
else if (kind == 6)                                                                       // a licking flame, foot at v = 1. Progress is seed + time
{
	float up = 1 - UV.y, t = Progress;
	float wave = sin(up * 5.0 - t * 7.0 + t * 0.13) * 0.16 * up + sin(up * 11.0 - t * 11.0) * 0.07 * up;
	float x = p.x + wave;
	float wide = 0.62 * pow(saturate(up * 5.0), 0.6) * pow(saturate(1 - up), 0.75) * (1 + 0.15 * sin(t * 9.0 + up * 4));
	float body = saturate(1 - abs(x) / max(wide, 0.001));
	float tongues = 0.72 + 0.28 * sin(x * 13.0 + t * 5.0 + up * 6.0);
	s = smoothstep(0.0, 0.55, body) * tongues * (1.15 - 0.75 * up) + pow(body, 3) * saturate(1 - up * 1.5) * 0.9;
}
else if (kind == 7)                                                                       // a lump of smoke
{
	float lump = 0.11 * sin(a * 3 + Progress * 17) + 0.08 * sin(a * 5 - Progress * 29) + 0.05 * sin(a * 9 + Progress * 11);
	s = smoothstep(1.0, 0.35, r + lump + 0.1) * (0.8 + 0.2 * sin(p.x * 5 + Progress * 9) * sin(p.y * 6 - Progress * 5));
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
        # The heart of a flame is brighter and yellower than its edge.
        lit = custom(m, "float hot = (abs(Kind - 6) < 0.5) ? Shape * Shape : 0; return Tint * Shape * (1 + 1.6 * hot) + float3(0.55, 0.42, 0.10) * (Tint.r > Tint.g ? 1 : 0.35) * hot * Shape;",
                     {"Tint": tint, "Shape": shape, "Kind": data1(m, 4, 750, 0.0)})
        out(lit, P.MP_EMISSIVE_COLOR)
    else:
        out(tint, P.MP_EMISSIVE_COLOR)
        out(shape, P.MP_OPACITY)
    finish(m)

# ------------------------------------------------------------------ the other maps
CRACKS = """
struct FCracks
{
	float2 Hash2(float2 p) { return frac(sin(float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)))) * 43758.5453); }
	/** x: distance to the nearest crack between plates, y: a number for the plate. */
	float2 Plates(float2 p)
	{
		float2 n = floor(p), f = frac(p), mg = 0, r1 = 0, r2 = 8;
		float d1 = 64, d2 = 64;
		for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++)
		{
			float2 g = float2(i, j), r = g + 0.12 + 0.76 * Hash2(n + g) - f;
			float d = dot(r, r);
			if (d < d1) { d2 = d1; r2 = r1; d1 = d; r1 = r; mg = g; }
			else if (d < d2) { d2 = d; r2 = r; }
		}
		float best = dot(0.5 * (r1 + r2), normalize(r2 - r1));
		return float2(best, Hash2(n + mg).x);
	}
} C;
"""


def where(material):
    return {"WorldPos": node(material, unreal.MaterialExpressionWorldPosition, -800, 0),
            "Time": node(material, unreal.MaterialExpressionTime, -800, 100),
            "Color": node(material, unreal.MaterialExpressionVectorParameter, -800, 200, parameter_name="Color", default_value=unreal.LinearColor(0.1, 0.08, 0.08, 1))}


def ground(name, code):
    """The code returns the colour and sets Light (what glows) and Rough. One node for all three, because the plates are costly to work out."""
    material = new_material(name)
    all_in_one = custom(material, NOISE + CRACKS + code, where(material), {"Light": 3, "Rough": 1})
    out(all_in_one, P.MP_BASE_COLOR, "return")
    out(all_in_one, P.MP_EMISSIVE_COLOR, "Light")
    out(all_in_one, P.MP_ROUGHNESS, "Rough")
    finish(material)


# Hellforge: scorched plates. The cracks glow, but far less than anything that can hurt you.
ground("M_FloorHell", """
float2 w = WorldPos.xy, bend = float2(N.Clouds(w / 170.0), N.Clouds(w / 170.0 + 31.0)) - 0.5;
float2 v = C.Plates(w / 330.0 + bend * 0.55);
float2 u = C.Plates(w / 95.0 + bend * 1.1);
float ash = N.Clouds(w / 260.0 + 5.0), fine = N.Value(w / 7.0), mid = N.Clouds(w / 48.0);
float3 c = Color * lerp(0.55, 1.35, v.y) * lerp(0.55, 1.4, mid) * lerp(0.86, 1.1, fine);
c *= lerp(0.45, 1, smoothstep(0.0, 0.05, u.x));
c = lerp(c, float3(0.15, 0.13, 0.125), 0.6 * smoothstep(0.58, 0.80, ash));
c = lerp(c, float3(0.012, 0.009, 0.010), 0.8 * smoothstep(0.62, 0.78, N.Clouds(w / 390.0 + 60.0)));
c *= lerp(0.15, 1, smoothstep(0.008, 0.06, v.x));
// The gear of the clankers, painted in the middle and half burnt off.
float r = length(w), a = atan2(w.y, w.x);
float teeth = 470 + 46 * smoothstep(-0.25, 0.25, sin(a * 12));
float mark = step(400, r) * step(r, teeth) + step(150, r) * step(r, 186) + step(186, r) * step(r, 400) * step(abs(sin(a * 3)) * r, 22);
c = lerp(c, float3(0.25, 0.018, 0.010), saturate(mark) * 0.75 * smoothstep(0.34, 0.62, N.Clouds(w / 70.0 + 3.0)));
Rough = lerp(0.85, 0.34, saturate(smoothstep(0.62, 0.78, N.Clouds(w / 390.0 + 60.0)) + 0.35 * v.y * mid));
float heat = smoothstep(0.36, 0.66, N.Clouds(w / 640.0 + 17.0));
float flow = 0.65 + 0.35 * sin(Time * 0.9 + N.Clouds(w / 130.0) * 14.0);
float core = 1 - smoothstep(0.003, 0.017, v.x), halo = pow(saturate(1 - v.x / 0.16), 3);
Light = (float3(1.0, 0.24, 0.025) * core * 0.26 + float3(0.8, 0.07, 0.006) * halo * 0.075) * heat * flow;
return c;
""")

# The sea of lava around it: dark crust that drifts, bright where it breaks.
ground("M_Lava", """
float2 w = WorldPos.xy, drift = float2(Time * 9.0, Time * 4.0);
float2 bend = float2(N.Clouds((w + drift) / 420.0), N.Clouds((w - drift) / 420.0 + 31.0)) - 0.5;
float2 v = C.Plates((w + drift) / 620.0 + bend * 1.3), u = C.Plates((w + drift * 1.4) / 210.0 + bend * 1.8);
float hot = N.Clouds((w - drift * 0.6) / 1300.0 + Time * 0.02);
float open = smoothstep(0.52, 0.74, hot);
float crack = 1 - smoothstep(0.0, lerp(0.05, 0.22, open), v.x), small = 1 - smoothstep(0.0, 0.07 + 0.2 * open, u.x);
float heat = saturate(crack + small * 0.45 + open * 0.16 + pow(saturate(1 - v.x / 0.3), 3) * 0.25);
float pulse = 0.85 + 0.15 * sin(Time * 1.3 + hot * 20.0);
Light = lerp(float3(0.035, 0.008, 0.004), lerp(float3(0.75, 0.065, 0.006), float3(1.35, 0.36, 0.035), heat * heat), heat) * pulse;
Rough = 0.9;
return float3(0.03, 0.02, 0.02);
""")

# Reactor Nine: poured concrete, cracked, with old markings and things growing in the joints.
ground("M_FloorReactor", """
float2 w = WorldPos.xy, p = w / 400.0, cell = floor(p), g = abs(frac(p) - 0.5);
float n = N.Hash(cell), mid = N.Clouds(w / 55.0), big = N.Clouds(w / 420.0 + 8.0), fine = N.Value(w / 6.0);
float2 v = C.Plates(w / 210.0 + (float2(mid, N.Clouds(w / 55.0 + 9.0)) - 0.5) * 0.5);
float3 c = Color * lerp(0.80, 1.14, n) * lerp(0.62, 1.32, mid) * lerp(0.92, 1.06, fine) * lerp(0.7, 1.2, big);
float broken = smoothstep(0.45, 0.62, N.Clouds(w / 520.0 + 44.0));
c *= lerp(1, 0.32, broken * (1 - smoothstep(0.006, 0.028, v.x)));
c *= lerp(1, 0.30, smoothstep(0.488, 0.494, max(g.x, g.y)));
c = lerp(c, float3(0.055, 0.075, 0.022), 0.75 * smoothstep(0.60, 0.80, N.Clouds(w / 300.0 + 71.0)));   // moss
c = lerp(c, float3(0.030, 0.028, 0.024), 0.7 * smoothstep(0.66, 0.80, N.Clouds(w / 240.0 + 20.0)));      // oil
float worn = smoothstep(0.30, 0.52, N.Clouds(w / 62.0 + 11.0));
float2 lane = abs(frac(w / 1600.0) - 0.5);
float tape = smoothstep(0.4865, 0.488, max(lane.x, lane.y));
float stripe = step(0.5, frac((w.x + w.y) / 90.0));
c = lerp(c, lerp(float3(0.018, 0.018, 0.016), float3(0.50, 0.33, 0.012), stripe), tape * worn * 0.85);
// The sign, painted in the middle.
float r = length(w), a = atan2(w.y, w.x);
float blade = step(150, r) * step(r, 470) * step(0.0, cos(a * 3));
float sign = saturate(blade + step(r, 92) + step(520, r) * step(r, 556));
c = lerp(c, float3(0.46, 0.31, 0.012), sign * worn * 0.72);
// Puddles, where the concrete has sunk.
float wet = smoothstep(0.62, 0.70, N.Clouds(w / 350.0 + 27.0) + 0.05 * mid);
c *= lerp(1, 0.45, wet);
Rough = lerp(0.82, 0.10, wet);
broken = smoothstep(0.52, 0.68, N.Clouds(w / 520.0 + 44.0));
float pulse = 0.6 + 0.4 * sin(Time * 0.8 + mid * 9.0);
Light = float3(0.22, 1.0, 0.05) * broken * pulse * ((1 - smoothstep(0.002, 0.014, v.x)) * 0.24 + pow(saturate(1 - v.x / 0.09), 3) * 0.05);
return c;
""")

ground("M_Wasteland", """
float2 w = WorldPos.xy;
float2 v = C.Plates(w / 260.0 + (N.Clouds(w / 120.0) - 0.5) * 0.8);
float mid = N.Clouds(w / 340.0), big = N.Clouds(w / 2100.0 + 3.0);
float3 c = lerp(Color * 0.65, Color * float3(1.7, 1.45, 1.1), mid) * lerp(0.6, 1.25, big);
c *= lerp(0.45, 1, smoothstep(0.0, 0.06, v.x));
float deep = N.Clouds(w / 900.0 + 50.0), pool = smoothstep(0.66, 0.72, deep), rim = smoothstep(0.60, 0.67, deep) * (1 - pool);
float swirl = N.Clouds(w / 190.0 + float2(Time * 0.05, -Time * 0.03) + N.Clouds(w / 260.0) * 2.0);
Light = float3(0.20, 0.85, 0.05) * (pool * lerp(0.30, 1.0, smoothstep(0.35, 0.7, swirl)) + rim * 0.08);
Rough = lerp(0.8, 0.2, pool);
return lerp(c, float3(0.020, 0.040, 0.012), smoothstep(0.62, 0.68, deep));
""")


def dome(name, code):
    material = new_material(name)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    out(custom(material, NOISE + code, {"WorldPos": node(material, unreal.MaterialExpressionWorldPosition, -800, 0), "Time": node(material, unreal.MaterialExpressionTime, -800, 200)}), P.MP_EMISSIVE_COLOR)
    finish(material)


dome("M_SkyHell", """
float3 d = normalize(WorldPos);
float h = saturate(d.z * 1.5);
float3 c = lerp(float3(1.0, 0.20, 0.03), float3(0.26, 0.025, 0.018), smoothstep(0.0, 0.30, h));
c = lerp(c, float3(0.022, 0.008, 0.012), smoothstep(0.22, 0.85, h)) * 0.75;
// Rolling smoke lit from underneath, thickest over the volcano.
float2 flat = d.xy / (d.z + 0.14);
float2 roll = float2(Time * 0.012, Time * 0.005);
float big = N.Clouds(flat * 1.25 + roll), small = N.Clouds(flat * 3.6 - roll * 1.7 + big * 1.4);
float smoke = smoothstep(0.36, 0.72, big * 0.65 + small * 0.4) * smoothstep(0.01, 0.12, d.z);
float under = pow(saturate(1.12 - small), 3) * (1 - smoothstep(0.05, 0.75, d.z));
c = lerp(c, float3(0.020, 0.011, 0.013) + float3(0.85, 0.13, 0.015) * under * 0.85, smoke * 0.88);
float peak = saturate(dot(d, normalize(float3(-0.86, -0.50, 0.30))));
c += float3(1.0, 0.24, 0.035) * (pow(peak, 7) * 0.40 + pow(peak, 45) * 0.8) * (0.8 + 0.2 * sin(Time * 2.3) * sin(Time * 3.7));
// Lightning in the ash cloud, now and then.
float strike = step(0.965, N.Hash(floor(float2(Time * 5.0, 3.0)))) * step(0.5, frac(Time * 17.0));
c += float3(0.9, 0.30, 0.16) * strike * pow(peak, 16) * smoothstep(0.4, 0.75, small) * 0.45;
return c;
""")

dome("M_SkyReactor", """
float3 d = normalize(WorldPos);
float h = saturate(d.z * 1.4);
float3 c = lerp(float3(0.62, 0.66, 0.16), float3(0.24, 0.34, 0.12), smoothstep(0.0, 0.32, h));
c = lerp(c, float3(0.045, 0.085, 0.060), smoothstep(0.25, 0.95, h)) * 0.72;
float2 flat = d.xy / (d.z + 0.15);
float2 roll = float2(-Time * 0.007, Time * 0.004);
float big = N.Clouds(flat * float2(1.0, 1.7) + roll), small = N.Clouds(flat * 3.3 + roll * 2.0 + big);
float cloud = smoothstep(0.38, 0.74, big * 0.7 + small * 0.35) * smoothstep(0.01, 0.13, d.z);
c = lerp(c, lerp(float3(0.36, 0.44, 0.13), float3(0.050, 0.080, 0.050), smoothstep(0.3, 0.75, small)), cloud * 0.8);
// The clouds light up round the beam from the core, and rings drift out from it.
float3 plant = normalize(float3(1, 0, 0.42));
float near = saturate(dot(d, plant));
float ripple = 0.5 + 0.5 * sin(acos(near) * 42.0 - Time * 1.1);
c += float3(0.28, 1.0, 0.20) * (pow(near, 10) * 0.34 + pow(near, 60) * 0.45 + pow(near, 5) * ripple * 0.05 * cloud);
float sun = saturate(dot(d, normalize(float3(-0.62, 0.66, 0.26))));
c += float3(0.95, 0.92, 0.40) * (pow(sun, 14) * 0.20 + smoothstep(0.9986, 0.9992, sun) * 0.45);
return c;
""")

m = new_material("M_Beam")
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("two_sided", True)
out(custom(m, NOISE + """
float side = pow(saturate(abs(dot(normalize(Normal.xy + 0.0001), normalize(View.xy + 0.0001)))), 2.5);
float climb = N.Clouds(float2(WorldPos.x + WorldPos.y, WorldPos.z - Time * 900.0) / float2(260.0, 900.0));
float fade = saturate(1 - WorldPos.z / 17000.0);
return Color * Glow * side * lerp(0.35, 1.25, climb) * fade * fade;
""", {"WorldPos": node(m, unreal.MaterialExpressionWorldPosition, -800, 0), "Time": node(m, unreal.MaterialExpressionTime, -800, 100),
      "Normal": node(m, unreal.MaterialExpressionPixelNormalWS, -800, 200), "View": node(m, unreal.MaterialExpressionCameraVectorWS, -800, 300),
      "Color": node(m, unreal.MaterialExpressionVectorParameter, -800, 400, parameter_name="Color", default_value=unreal.LinearColor(0.3, 1, 0.3, 1)),
      "Glow": node(m, unreal.MaterialExpressionScalarParameter, -800, 500, parameter_name="Glow", default_value=0.5)}), P.MP_EMISSIVE_COLOR)
finish(m)
unreal.log("SCRAP all materials done")
