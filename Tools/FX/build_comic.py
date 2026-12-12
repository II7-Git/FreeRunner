# -*- coding: utf-8 -*-
"""Pop-art "comic cut" presentation (2026-12-13, user-approved plan A).

Big moves (wall jump, heavy landing, parapet jump, climb boost, bonus) briefly turn the realistic frame into a printed
comic panel, then it clears from the centre out. The world stays realistic the rest of the time. This script builds:
  * /Game/FreeRunner/FX/Materials/M_FR_ComicCut   post process (after tonemapping): posterised + saturated colour,
        halftone dots in the shadows, ink outlines from depth/normal edges, CMYK-style plate misregistration,
        Ben-Day dot frame in the event colour, a short white impact flash. Parameters Amount, Age, Tint (C++ drives).
  * /Game/FreeRunner/Materials/M_FR_SpeedLines    rebuilt in comic style: white focus lines with ink edges animated
        "on twos" (12 fps steps) + halftone corners. Same `Intensity` parameter as before.
  * /Game/FreeRunner/UI/Materials/M_FR_UI_ComicBurst  UI starburst behind the action words: spiky balloon in the
        action colour, halftone dots, ink outline + offset drop shadow. Parameters Color, Seed.
  * DA_FX comic fields (ComicCut / HitStop / FOVPunch per event, ComicCutMaterial and timings) from COMIC below.

Do not edit these assets in the editor; change this file and run:
    exec(open('D:/UnrealProject/FreeRunner/Tools/FX/build_comic.py', encoding='utf-8').read())
    build_all()
The action-word balloon widget itself is built by Tools/UI/build_run_ui.py (ActionWordBurst).
"""
import unreal

COMIC_CUT_PATH = '/Game/FreeRunner/FX/Materials/M_FR_ComicCut'
SPEED_LINES_PATH = '/Game/FreeRunner/Materials/M_FR_SpeedLines'
UI_BURST_PATH = '/Game/FreeRunner/UI/Materials/M_FR_UI_ComicBurst'
DA_PATH = '/Game/FreeRunner/Data/DA_FX'

# Per DA_FX cue: (comic strength 0..1, hit stop seconds (real), FOV punch degrees: + = zoom in, - = widen).
# Only the big, deliberate moves get the full panel; frequent ones get just a punch so it does not get tiring.
COMIC = {
    'wall_jump':    (1.0, 0.05, 5.0),
    'land_heavy':   (1.0, 0.07, 6.0),
    'parapet_jump': (1.0, 0.06, 6.0),
    'climb_boost':  (0.85, 0.045, 4.0),
    'bonus':        (0.6, 0.0, 3.0),
    'speed_burst':  (0.0, 0.0, -5.0),
}
# Chain: cuts within comic_chain_window seconds count as a chain; only every comic_chain_peak_every-th one is full
# strength, the ones between are scaled by comic_chain_scale (strength, hit stop and punch).
COMIC_SETTINGS = dict(comic_cut_duration=0.35, comic_cut_hold_ratio=0.3, hit_stop_time_dilation=0.05,
                      fov_punch_duration=0.3, comic_chain_window=1.6, comic_chain_scale=0.45,
                      comic_chain_peak_every=3)

# ---------------------------------------------------------------------------------------------------------------
# HLSL
# ---------------------------------------------------------------------------------------------------------------

COMIC_CUT_HLSL = r'''
float2 uvC = GetDefaultSceneTextureUV(Parameters, PPI_PostProcessInput0);
float3 base = SceneTextureLookup(uvC, PPI_PostProcessInput0, false).rgb;
if (Amount <= 0.001) return base;

float2 pxC = GetSceneTextureBufferSize(PPI_PostProcessInput0).zw;
float res = View.ViewSizeAndInvSize.y / 1080.0;
float2 svp = Parameters.SvPosition.xy;
float2 vp = VUV;   // viewport UV from the ScreenPosition node (SvPosition is in output pixels after upscaling)

// Plate misregistration: red and blue plates slide apart a few pixels.
float2 shift = float2(1.0, 0.55) * pxC * 3.5 * max(res, 0.5) * Amount;
float3 col = float3(SceneTextureLookup(uvC + shift, PPI_PostProcessInput0, false).r, base.g,
                    SceneTextureLookup(uvC - shift, PPI_PostProcessInput0, false).b);

// Posterise to 4 tone steps and push saturation (print inks).
float L = dot(col, float3(0.299, 0.587, 0.114));
float3 satc = saturate(lerp(L.xxx, col, 1.8));
float q = (floor(saturate(L) * 4.0) + 0.6) / 4.0;
float3 pop = saturate(satc * (q / max(L, 0.03)));

// Ink outlines: depth (relative second derivative) + normal edges, read at the depth buffer's own resolution.
float2 uvD = GetDefaultSceneTextureUV(Parameters, PPI_SceneDepth);
float2 pxD = GetSceneTextureBufferSize(PPI_SceneDepth).zw * 1.5;
float dC = SceneTextureLookup(uvD, PPI_SceneDepth, false).r;
// The sky is a smooth gradient: tone steps drew a dark contour ring across it (2026-12-13), so keep it unstepped.
pop = lerp(pop, satc, smoothstep(5.0e5, 1.0e6, dC));
float dL = SceneTextureLookup(uvD - float2(pxD.x, 0), PPI_SceneDepth, false).r;
float dR = SceneTextureLookup(uvD + float2(pxD.x, 0), PPI_SceneDepth, false).r;
float dU = SceneTextureLookup(uvD - float2(0, pxD.y), PPI_SceneDepth, false).r;
float dB = SceneTextureLookup(uvD + float2(0, pxD.y), PPI_SceneDepth, false).r;
float dEdge = (abs(dL + dR - 2.0 * dC) + abs(dU + dB - 2.0 * dC)) / max(dC, 1.0);
float3 nL = SceneTextureLookup(uvD - float2(pxD.x, 0), PPI_WorldNormal, false).xyz;
float3 nR = SceneTextureLookup(uvD + float2(pxD.x, 0), PPI_WorldNormal, false).xyz;
float3 nU = SceneTextureLookup(uvD - float2(0, pxD.y), PPI_WorldNormal, false).xyz;
float3 nB = SceneTextureLookup(uvD + float2(0, pxD.y), PPI_WorldNormal, false).xyz;
float nEdge = distance(nL, nR) + distance(nU, nB);
float far = saturate((dC - 6000.0) / 20000.0);           // thin out lines on distant city clutter
float ink = saturate(smoothstep(0.015, 0.05, dEdge) + smoothstep(0.6, 1.1, nEdge) * (1.0 - far * 0.7));

// Halftone dots in the shadows (45 degree screen, ~7 px cells at 1080p).
float cellPx = 7.0 * max(res, 0.5);
float2 rp = float2(svp.x - svp.y, svp.x + svp.y) * 0.70710678 / cellPx;
float dd = length(frac(rp) - 0.5);
float dotR = sqrt(saturate((1.0 - L) - 0.3)) * 0.62;
float dots = 1.0 - smoothstep(dotR - 0.07, dotR + 0.07, dd);
pop = lerp(pop, pop * 0.22, dots * 0.9);

// Ben-Day frame in the event colour, bigger dots towards the corners.
float2 cd = (vp - 0.5) * float2(View.ViewSizeAndInvSize.x * View.ViewSizeAndInvSize.w, 1.0);
float r = length(cd);
float frame = smoothstep(0.55, 1.0, r);
float2 bp = svp / (13.0 * max(res, 0.5));
float bd = length(frac(bp) - 0.5);
float bR = frame * 0.55;
float bdots = 1.0 - smoothstep(bR - 0.06, bR + 0.06, bd);
pop = lerp(pop, Tint, frame * 0.35);
pop = lerp(pop, Tint * 0.3, bdots * frame);
pop = lerp(pop, float3(0.03, 0.02, 0.05), ink);

// Short white impact flash at the very start. Only full-strength cuts flash (weakened chain cuts and
// the small bonus cut stay flash-free), and it fades out quadratically - 0.35 flat was harsh in chains.
float flashT = saturate(1.0 - Age / 0.06);
pop = lerp(pop, float3(1, 1, 1), flashT * flashT * 0.22 * smoothstep(0.6, 0.9, Amount));

// Clears from the centre outwards in the second part of the cut, dissolving through big halftone dots.
float reveal = smoothstep(0.3, 1.0, Age) * 1.3;
float band = saturate((r - reveal + 0.05) / 0.22);
float2 mp = svp / (18.0 * max(res, 0.5));
float md = length(frac(mp + float2(0.5, 0.0) * floor(mp.y)) - 0.5);
float mR = band * 0.75;
float mask = band >= 1.0 ? 1.0 : 1.0 - smoothstep(mR - 0.05, mR + 0.05, md);
return lerp(base, pop, saturate(Amount * mask));
'''

SPEED_LINES_HLSL = r'''
float2 d = UV.xy - 0.5;
d.x *= 1.777;
float r = length(d);
float a = atan2(d.y, d.x);
float step12 = floor(T * 12.0);                         // animated "on twos" like hand-drawn frames
float n = sin(a * 61.0 + step12 * 2.3) * sin(a * 23.0 + step12 * 1.7);
float core = smoothstep(0.62, 0.8, n);
float rim = smoothstep(0.42, 0.56, n);
float m = saturate((r - 0.46) / 0.38);
m *= m;
float3 c = Scene.rgb;
c = lerp(c, float3(0.02, 0.01, 0.04), saturate(rim - core) * m * I * 0.75);
c = lerp(c, float3(1, 1, 1), core * m * I * 0.85);
// Halftone corners at full speed.
float cm = saturate((r - 0.6) / 0.35) * I;
float2 hp = UV.xy * float2(1.777, 1.0) * 70.0;
float hd = length(frac(hp) - 0.5);
float hr = cm * 0.5;
float hdots = (1.0 - smoothstep(hr - 0.06, hr + 0.06, hd)) * step(0.02, cm);
c = lerp(c, c * 0.35, hdots * 0.55);
return c;
'''

UI_BURST_HLSL = r'''
float2 p = UV * 2.0 - 1.0;
float N = 13.0;
float aa = 0.015;

// Spiky balloon radius along angle a; Seed varies spike lengths.
float r = length(p);
float a = atan2(p.y, p.x) / 6.2831853 + 0.5;
float k = floor(a * N);
float f = frac(a * N);
float h = frac(sin((k + Seed) * 12.9898) * 43758.5453);
float h2 = frac(sin((fmod(k + 1.0, N) + Seed) * 12.9898) * 43758.5453);
float spike = 1.0 - abs(f * 2.0 - 1.0);
float R = 0.6 + spike * (0.2 + 0.18 * lerp(h, h2, step(0.5, f)));

float2 ps = p - float2(0.07, 0.08);
float rs = length(ps);
float as_ = atan2(ps.y, ps.x) / 6.2831853 + 0.5;
float ks = floor(as_ * N);
float fs = frac(as_ * N);
float hs = frac(sin((ks + Seed) * 12.9898) * 43758.5453);
float hs2 = frac(sin((fmod(ks + 1.0, N) + Seed) * 12.9898) * 43758.5453);
float Rs = 0.6 + (1.0 - abs(fs * 2.0 - 1.0)) * (0.2 + 0.18 * lerp(hs, hs2, step(0.5, fs)));

float outer = 1.0 - smoothstep(R - aa, R + aa, r);
float fill = 1.0 - smoothstep(R - 0.07 - aa, R - 0.07 + aa, r);
float shadow = 1.0 - smoothstep(Rs - aa, Rs + aa, rs);

// Halftone dots in the fill, larger towards the rim.
float2 g = float2(UV.x - UV.y, UV.x + UV.y) * 0.70710678 * 26.0;
float dd = length(frac(g) - 0.5);
float rad = 0.08 + 0.34 * saturate(r / R);
float dots = 1.0 - smoothstep(rad - 0.05, rad + 0.05, dd);
float3 fc = lerp(Color, Color * 0.5, dots);
fc = lerp(fc, lerp(Color, float3(1, 1, 1), 0.55), 1.0 - smoothstep(0.0, 0.42, r));

float3 inkc = float3(0.02, 0.01, 0.04);
float3 rgb = lerp(inkc, fc, fill);
float alpha = max(outer, shadow * 0.95);
return float4(rgb, alpha);
'''

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


def _open_material(path):
    if EAL.does_asset_exist(path):
        mat = unreal.load_asset(path)
        MEL.delete_all_material_expressions(mat)
        return mat
    folder, name = path.rsplit('/', 1)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())


def _node(mat, cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)


def _scalar(mat, name, value, x, y):
    n = _node(mat, unreal.MaterialExpressionScalarParameter, x, y)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', value)
    return n


def _vector(mat, name, value, x, y):
    n = _node(mat, unreal.MaterialExpressionVectorParameter, x, y)
    n.set_editor_property('parameter_name', name)
    n.set_editor_property('default_value', unreal.LinearColor(*value))
    return n


def _scene_tex(mat, tex_id, x, y):
    n = _node(mat, unreal.MaterialExpressionSceneTexture, x, y)
    n.set_editor_property('scene_texture_id', tex_id)
    return n


def _custom(mat, code, inputs, out_type, desc, x=-400, y=0):
    c = _node(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property('code', code)
    c.set_editor_property('output_type', out_type)
    c.set_editor_property('description', desc)
    ins = []
    for name in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', name)
        ins.append(ci)
    c.set_editor_property('inputs', ins)
    return c


def _post_process(mat, priority):
    mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    mat.set_editor_property('blendable_priority', priority)


def _finish(mat, path):
    MEL.recompile_material(mat)
    EAL.save_asset(path, False)
    return path


def build_comic_cut_material():
    mat = _open_material(COMIC_CUT_PATH)
    _post_process(mat, 0)
    # Scene texture nodes are wired in (unused by the code's own math) so the material declares the scene textures
    # the Custom node reads through SceneTextureLookup.
    color = _scene_tex(mat, unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, -900, -200)
    depth = _scene_tex(mat, unreal.SceneTextureId.PPI_SCENE_DEPTH, -900, 0)
    normal = _scene_tex(mat, unreal.SceneTextureId.PPI_WORLD_NORMAL, -900, 200)
    amount = _scalar(mat, 'Amount', 0.0, -900, 400)
    age = _scalar(mat, 'Age', 0.0, -900, 500)
    tint = _vector(mat, 'Tint', (1.0, 0.82, 0.05, 1.0), -900, 600)
    vuv = _node(mat, unreal.MaterialExpressionScreenPosition, -900, 700)
    c = _custom(mat, COMIC_CUT_HLSL, ['SceneIn', 'DepthIn', 'NormalIn', 'Amount', 'Age', 'Tint', 'VUV'],
                unreal.CustomMaterialOutputType.CMOT_FLOAT3, 'FR Comic Cut')
    MEL.connect_material_expressions(vuv, 'ViewportUV', c, 'VUV')
    MEL.connect_material_expressions(color, 'Color', c, 'SceneIn')
    MEL.connect_material_expressions(depth, 'Color', c, 'DepthIn')
    MEL.connect_material_expressions(normal, 'Color', c, 'NormalIn')
    MEL.connect_material_expressions(amount, '', c, 'Amount')
    MEL.connect_material_expressions(age, '', c, 'Age')
    MEL.connect_material_expressions(tint, '', c, 'Tint')
    MEL.connect_material_property(c, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return _finish(mat, COMIC_CUT_PATH)


def build_speed_lines_material():
    mat = _open_material(SPEED_LINES_PATH)
    _post_process(mat, 1)
    scene = _scene_tex(mat, unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0, -900, -100)
    uv = _node(mat, unreal.MaterialExpressionScreenPosition, -900, 100)
    intensity = _scalar(mat, 'Intensity', 0.0, -900, 250)
    time = _node(mat, unreal.MaterialExpressionTime, -900, 350)
    c = _custom(mat, SPEED_LINES_HLSL, ['UV', 'Scene', 'I', 'T'],
                unreal.CustomMaterialOutputType.CMOT_FLOAT3, 'FR Comic Speed Lines')
    MEL.connect_material_expressions(uv, 'ViewportUV', c, 'UV')
    MEL.connect_material_expressions(scene, 'Color', c, 'Scene')
    MEL.connect_material_expressions(intensity, '', c, 'I')
    MEL.connect_material_expressions(time, '', c, 'T')
    MEL.connect_material_property(c, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return _finish(mat, SPEED_LINES_PATH)


def build_ui_burst_material():
    mat = _open_material(UI_BURST_PATH)
    mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_UI)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    uv = _node(mat, unreal.MaterialExpressionTextureCoordinate, -900, -100)
    color = _vector(mat, 'Color', (1.0, 0.78, 0.05, 1.0), -900, 50)
    seed = _scalar(mat, 'Seed', 0.0, -900, 250)
    c = _custom(mat, UI_BURST_HLSL, ['UV', 'Color', 'Seed'],
                unreal.CustomMaterialOutputType.CMOT_FLOAT4, 'FR UI Comic Burst')
    MEL.connect_material_expressions(uv, '', c, 'UV')
    MEL.connect_material_expressions(color, '', c, 'Color')
    MEL.connect_material_expressions(seed, '', c, 'Seed')
    rgb = _node(mat, unreal.MaterialExpressionComponentMask, -150, -60)
    for ch, v in (('r', True), ('g', True), ('b', True), ('a', False)):
        rgb.set_editor_property(ch, v)
    alpha = _node(mat, unreal.MaterialExpressionComponentMask, -150, 80)
    for ch, v in (('r', False), ('g', False), ('b', False), ('a', True)):
        alpha.set_editor_property(ch, v)
    MEL.connect_material_expressions(c, '', rgb, '')
    MEL.connect_material_expressions(c, '', alpha, '')
    MEL.connect_material_property(rgb, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
    return _finish(mat, UI_BURST_PATH)


def apply_fx_set():
    """Writes the comic fields into DA_FX (keeps the systems/colours build_fx.py set)."""
    ds = EAL.load_asset(DA_PATH)
    if not isinstance(ds, unreal.FRFXSet):
        raise RuntimeError('DA_FX is not an FRFXSet (run build_fx.py first)')
    names = ['jump', 'land', 'land_heavy', 'wall_run_trail', 'wall_jump', 'slide', 'climb_start', 'climb_boost',
             'parapet_jump', 'speed_burst', 'fall_impact', 'respawn', 'bonus']
    for prop in names:
        cue = ds.get_editor_property(prop)
        comic, hit_stop, punch = COMIC.get(prop, (0.0, 0.0, 0.0))
        cue.set_editor_property('comic_cut', comic)
        cue.set_editor_property('hit_stop', hit_stop)
        cue.set_editor_property('fov_punch', punch)
        ds.set_editor_property(prop, cue)
    ds.set_editor_property('comic_cut_material', unreal.load_asset(COMIC_CUT_PATH))
    for prop, value in COMIC_SETTINGS.items():
        ds.set_editor_property(prop, value)
    EAL.save_asset(DA_PATH, False)
    return ds


def build_all():
    out = [build_comic_cut_material(), build_speed_lines_material(), build_ui_burst_material()]
    apply_fx_set()
    return out
