# -*- coding: utf-8 -*-
"""Parkour FX (2026-12-08, cartoon/neon style, user-approved design).

Builds everything the FX component uses, from tables in this file:
  * materials  /Game/FreeRunner/FX/Materials/M_FR_FX_*  (shapes drawn by math in a Custom node: ring, star, streak,
    ribbon, puff; bright fill with a dark outline, unlit, translucent, colour = particle colour)
  * systems    /Game/FreeRunner/FX/NS_FR_*  (Niagara, built through the editor's Niagara toolset)
  * data asset /Game/FreeRunner/Data/DA_FX  (UFRFXSet: which system/colour/scale each movement event uses)

Do not edit the assets in the editor; change the tables here and run again:
    exec(open('D:/UnrealProject/FreeRunner/Tools/FX/build_fx.py', encoding='utf-8').read())
    await build_all()
Then check in PIE with Tools/FX/check_fx.py (and build_fx.repair(...) for any BAD emitter).

Every system exposes User.Color (LinearColor) and User.Scale (float); UFRMovementFXComponent sets them per event.
`call_tool` is the editor MCP Python helper (only available when run through the MCP python tool).
"""
import json

import unreal

FX_DIR = '/Game/FreeRunner/FX/'
MAT_DIR = FX_DIR + 'Materials/'
DA_PATH = '/Game/FreeRunner/Data/DA_FX'
PLANE_MESH = '/Engine/BasicShapes/Plane.Plane'

# Palette (matches the run UI: yellow, magenta, cyan, lime). Values > 1 are fine: the materials multiply by Glow.
PALETTE = dict(
    cyan=(0.05, 0.85, 1.0, 1.0),
    magenta=(1.0, 0.08, 0.75, 1.0),
    yellow=(1.0, 0.82, 0.05, 1.0),
    lime=(0.45, 1.0, 0.1, 1.0),
    white=(1.0, 1.0, 1.0, 1.0),
    dust=(0.55, 0.52, 0.5, 1.0),
)

# ---------------------------------------------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------------------------------------------

# Shared tail of every shape: `core` (0..1 bright fill), `edge` (0..1 fill + outline) -> float4(rgb, opacity).
_SHAPE_TAIL = r'''
float3 bright = Col * Glow;
float3 rgb = lerp(Outline, bright, core);
rgb = lerp(rgb, float3(1, 1, 1) * Glow, hot * HotAmount);
return float4(rgb, saturate(edge * Alpha));
'''

# Each body reads UV (0..1) and sets core / edge / hot. p = centred coords (-1..1), y up.
SHAPES = {
    # Thin ring at radius 0.78 with a dark rim on both sides.
    'Ring': r'''
float2 p = UV * 2 - 1;
float r = length(p);
float d = abs(r - 0.76);
float aa = max(fwidth(r) * 1.5, 0.002);
float core = 1 - smoothstep(0.075 - aa, 0.075 + aa, d);
float edge = 1 - smoothstep(0.14 - aa, 0.14 + aa, d);
float hot = 1 - smoothstep(0.025 - aa, 0.025 + aa, d);
''',
    # Five-point cartoon star (iq's sdStar5), outlined.
    'Star': r'''
float2 p = float2(UV.x * 2 - 1, 1 - UV.y * 2) * 1.15;
const float2 k1 = float2(0.809016994375, -0.587785252292);
const float2 k2 = float2(-k1.x, k1.y);
p.x = abs(p.x);
p -= 2.0 * max(dot(k1, p), 0.0) * k1;
p -= 2.0 * max(dot(k2, p), 0.0) * k2;
p.x = abs(p.x);
p.y -= 0.72;
float2 ba = 0.45 * float2(-k1.y, k1.x) - float2(0, 1);
float h = clamp(dot(p, ba) / dot(ba, ba), 0.0, 0.72);
float d = length(p - ba * h) * sign(p.y * ba.x - p.x * ba.y);
float aa = max(fwidth(d) * 1.5, 0.002);
float core = 1 - smoothstep(-aa, aa, d);
float edge = 1 - smoothstep(0.12 - aa, 0.12 + aa, d);
float hot = 1 - smoothstep(-0.18 - aa, -0.18 + aa, d);
''',
    # Ellipse along V; the sprite size gives the length (velocity-aligned sprites stretch along the velocity).
    # Keep the shape nearly as wide as the sprite: a 3:1 ellipse in a 8cm sprite was under 2cm wide = invisible.
    'Streak': r'''
float2 p = UV * 2 - 1;
float d = length(float2(p.x * 1.25, p.y));
float aa = max(fwidth(d) * 1.5, 0.002);
float core = 1 - smoothstep(0.55 - aa, 0.55 + aa, d);
float edge = 1 - smoothstep(0.92 - aa, 0.92 + aa, d);
float hot = 1 - smoothstep(0.22 - aa, 0.22 + aa, d);
''',
    # Ribbon: bright band across V with dark edges; U (along the ribbon) fades the far end.
    'Ribbon': r'''
float v = abs(UV.y * 2 - 1);
float aa = max(fwidth(v) * 1.5, 0.002);
float core = 1 - smoothstep(0.38 - aa, 0.38 + aa, v);
float edge = 1 - smoothstep(0.78 - aa, 0.78 + aa, v);
float hot = 1 - smoothstep(0.12 - aa, 0.12 + aa, v);
''',
    # Comic "KAPOW" explosion flash: ten soft spikes around a hot centre, outlined.
    'Burst': r'''
float2 p = UV * 2 - 1;
float r = length(p);
float a = atan2(p.y, p.x);
float spike = 0.5 + 0.42 * pow(0.5 + 0.5 * cos(a * 10.0), 3.0);
float d = r - spike;
float aa = max(fwidth(d) * 1.5, 0.002);
float core = 1 - smoothstep(-0.1 - aa, -0.1 + aa, d);
float edge = 1 - smoothstep(-aa, aa, d);
float hot = 1 - smoothstep(0.28 - aa, 0.28 + aa, r);
''',
    # Four-point twinkle (astroid), for sparkles.
    'Twinkle': r'''
float2 p = abs(UV * 2 - 1);
float d = sqrt(p.x) + sqrt(p.y) - 0.95;
float aa = max(fwidth(d) * 1.5, 0.002);
float core = 1 - smoothstep(-0.12 - aa, -0.12 + aa, d);
float edge = 1 - smoothstep(-aa, aa, d);
float hot = 1 - smoothstep(-0.45 - aa, -0.45 + aa, d);
''',
    # Soft dust puff (no outline, no glow): handled by low Glow/Outline defaults in the table.
    'Puff': r'''
float2 p = UV * 2 - 1;
float r = length(p);
float core = 1;
float edge = pow(saturate(1 - r), 1.6) * 0.7;
float hot = 0;
''',
}

# Material defaults per shape: Glow (emissive multiplier), Outline colour, HotAmount (white centre).
MATERIALS = {
    'Ring':   dict(glow=3.0, outline=(0.02, 0.01, 0.05), hot=0.55),
    'Star':   dict(glow=3.0, outline=(0.02, 0.01, 0.05), hot=0.45),
    'Streak': dict(glow=3.0, outline=(0.02, 0.01, 0.05), hot=0.6),
    'Ribbon': dict(glow=2.5, outline=(0.02, 0.01, 0.05), hot=0.5),
    'Puff':   dict(glow=1.0, outline=(0.0, 0.0, 0.0), hot=0.0),
    'Burst':  dict(glow=3.5, outline=(0.02, 0.01, 0.05), hot=0.7),
    'Twinkle': dict(glow=4.0, outline=(0.02, 0.01, 0.05), hot=0.8),
}


def _material_path(shape):
    return MAT_DIR + 'M_FR_FX_' + shape


def build_material(shape):
    """M_FR_FX_<shape>: unlit translucent two-sided, Emissive/Opacity from a Custom node over UV and particle colour."""
    MEL = unreal.MaterialEditingLibrary
    EAL = unreal.EditorAssetLibrary
    path = _material_path(shape)
    cfg = MATERIALS[shape]
    if EAL.does_asset_exist(path):
        mat = unreal.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            'M_FR_FX_' + shape, MAT_DIR.rstrip('/'), unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('two_sided', True)
    for flag in ('used_with_niagara_sprites', 'used_with_niagara_ribbons', 'used_with_niagara_mesh_particles'):
        mat.set_editor_property(flag, True)

    def node(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    uv = node(unreal.MaterialExpressionTextureCoordinate, -900, -200)
    pcol = node(unreal.MaterialExpressionParticleColor, -900, 0)
    glow = node(unreal.MaterialExpressionScalarParameter, -900, 200)
    glow.set_editor_property('parameter_name', 'Glow')
    glow.set_editor_property('default_value', cfg['glow'])
    outline = node(unreal.MaterialExpressionVectorParameter, -900, 320)
    outline.set_editor_property('parameter_name', 'Outline')
    outline.set_editor_property('default_value', unreal.LinearColor(*cfg['outline'], 1))
    hot = node(unreal.MaterialExpressionScalarParameter, -900, 520)
    hot.set_editor_property('parameter_name', 'HotAmount')
    hot.set_editor_property('default_value', cfg['hot'])

    custom = node(unreal.MaterialExpressionCustom, -500, 0)
    custom.set_editor_property('code', SHAPES[shape] + _SHAPE_TAIL)
    custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom.set_editor_property('description', 'FR FX ' + shape)
    names = ['UV', 'Col', 'Alpha', 'Glow', 'Outline', 'HotAmount']
    ins = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n)
        ins.append(ci)
    custom.set_editor_property('inputs', ins)
    MEL.connect_material_expressions(uv, '', custom, 'UV')
    MEL.connect_material_expressions(pcol, 'RGB', custom, 'Col')
    MEL.connect_material_expressions(pcol, 'A', custom, 'Alpha')
    MEL.connect_material_expressions(glow, '', custom, 'Glow')
    MEL.connect_material_expressions(outline, '', custom, 'Outline')
    MEL.connect_material_expressions(hot, '', custom, 'HotAmount')

    rgb = node(unreal.MaterialExpressionComponentMask, -250, -60)
    rgb.set_editor_property('r', True)
    rgb.set_editor_property('g', True)
    rgb.set_editor_property('b', True)
    rgb.set_editor_property('a', False)
    alpha = node(unreal.MaterialExpressionComponentMask, -250, 80)
    for c, v in (('r', False), ('g', False), ('b', False), ('a', True)):
        alpha.set_editor_property(c, v)
    MEL.connect_material_expressions(custom, '', rgb, '')
    MEL.connect_material_expressions(custom, '', alpha, '')
    MEL.connect_material_property(rgb, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(alpha, '', unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(mat)
    EAL.save_asset(path, False)
    return path


def build_materials():
    return [build_material(s) for s in SHAPES]


# ---------------------------------------------------------------------------------------------------------------
# Niagara systems
# ---------------------------------------------------------------------------------------------------------------
# Every emitter starts from the engine's OmnidirectionalBurst template. The template's shape/velocity/size/colour
# modules are switched off and replaced by Set Parameters modules whose values are HLSL expressions, so each emitter
# is fully described by the table row below (no curves to author by hand).
#
# Expression helpers available in the strings (expanded by _expand):
#   {R0}..{R5}  per-particle random 0..1 (hashes of Particles.MaterialRandom, which InitializeParticle sets first)
#   {I}         0..1 spread over the burst (= Particles.MaterialRandom). Neither Engine.ExecutionIndex nor
#               Particles.UniqueID work here: the first is refused by stack HLSL expressions, and an expression that
#               reads UniqueID in the spawn script was silently dropped (the whole Set Parameters module did nothing).
#   {AGE}       Particles.NormalizedAge (update only)
#   {S}         User.Scale
#   {C}         User.Color
# One-shot systems simulate in local space: local +Z is the surface normal the C++ passes (ground up / wall out).

NS = 'NiagaraToolsets.NiagaraToolset_System.'
TEMPLATE_SYSTEM = '/Niagara/DefaultAssets/Templates/Systems/MinimalLightweight.MinimalLightweight'
TEMPLATE_EMITTER = '/Niagara/DefaultAssets/Templates/Emitters/OmnidirectionalBurst.OmnidirectionalBurst'
SPAWN_RATE_MODULE = '/Niagara/Modules/Emitter/SpawnRate.SpawnRate'
TEMPLATE_DISABLE = ('ShapeLocation', 'AddVelocity', 'ScaleSpriteSize', 'ScaleColor')

_RAND = 'frac(sin((Particles.MaterialRandom * 1000.0 + {k}.0 * 17.13) * 12.9898) * 43758.5453)'
_ANGLE = '(6.2831853 * ({I} + ({R5} - 0.5) * 0.35))'


def _expand(expr):
    out = expr.replace('{ANG}', _ANGLE)
    for k in range(6):
        out = out.replace('{R%d}' % k, '(' + _RAND.format(k=k) + ')')
    return (out.replace('{I}', 'Particles.MaterialRandom')
            .replace('{AGE}', 'Particles.NormalizedAge')
            .replace('{S}', 'User.Scale')
            .replace('{C}', 'User.Color'))


# Shared pieces --------------------------------------------------------------------------------------------------
FADE = '(1 - {AGE} * {AGE})'
EASE_OUT = '(1 - (1 - {AGE}) * (1 - {AGE}) * (1 - {AGE}))'
MAGENTA = 'float4(1.0, 0.08, 0.75, 1.0)'
CYAN = 'float4(0.05, 0.85, 1.0, 1.0)'


def _ring(life, start, grow, z=3.0, color='{C}', name='Ring'):
    """Flat ring (plane mesh) that pops outwards and fades."""
    return dict(name=name, render='mesh', shape='Ring', count=1, life=life,
                pos='float3(0, 0, %g)' % z, vel='float3(0, 0, 0)',
                color='float4((%s).rgb, (%s).a * %s)' % (color, color, FADE),
                scale='(%g + %g * %s) * {S} * float3(1, 1, 1)' % (start, grow, EASE_OUT))


def _streaks(count, life, radius, out_speed, up_speed, size, drag=2.5, gravity=-400.0, z=5.0, color='{C}',
             name='Streaks'):
    """Thick velocity-aligned streaks fired from a circle (local XY)."""
    return dict(name=name, render='sprite', shape='Streak', align='VelocityAligned', count=count, life=life,
                pos='float3(cos({ANG}), sin({ANG}), 0) * %g * {S} + float3(0, 0, %g)' % (radius, z),
                vel='(float3(cos({ANG}), sin({ANG}), 0) * %g + float3(0, 0, %g)) * (0.8 + 0.4 * {R1}) * {S}'
                    % (out_speed, up_speed),
                drag=drag, gravity=gravity,
                color='float4((%s).rgb, (%s).a * (1 - {AGE}))' % (color, color),
                size='float2(%g, %g) * {S} * (1 - 0.6 * {AGE})' % size)


def _stars(count, life, out_speed, up_speed, size, gravity, color='{C}', z=10.0, shape='Star', name='Stars'):
    """Spinning cartoon stars (or twinkles) thrown out of a circle."""
    return dict(name=name, render='sprite', shape=shape, align='Unaligned', count=count, life=life,
                pos='float3(cos({ANG}), sin({ANG}), 0) * 20 * {S} + float3(0, 0, %g)' % z,
                vel='(float3(cos({ANG}), sin({ANG}), 0) * %g * (0.7 + 0.6 * {R1}) + float3(0, 0, %g + 200 * {R2})) * {S}'
                    % (out_speed, up_speed),
                drag=1.0, gravity=gravity,
                color='float4((%s).rgb, (%s).a * (1 - pow({AGE}, 3)))' % (color, color),
                size='float2(1, 1) * %g * {S} * (0.6 + 0.4 * {R3}) * (1 - pow({AGE}, 3))' % size,
                rotation='{R4} * 360 + {AGE} * (360 + 360 * {R0}) * (({R2} > 0.5) ? 1 : -1)')


def _flash(life, size, z=20.0, color='{C}', name='Flash'):
    """Comic explosion flash: pops big in the first fifth of its life, wobbles, then shrinks away."""
    return dict(name=name, render='sprite', shape='Burst', align='Unaligned', count=1, life=life,
                pos='float3(0, 0, %g) * {S}' % z, vel='float3(0, 0, 0)', drag=0.0, gravity=0.0,
                color='float4((%s).rgb, (%s).a * (1 - pow({AGE}, 4)))' % (color, color),
                size='float2(1, 1) * %g * {S} * min({AGE} * 6, 1) * (1.05 - 0.35 * {AGE})' % size,
                rotation='{R4} * 36 + {AGE} * 40')


def _dust(count, life, speed, size, color='float4(0.55, 0.52, 0.5, 0.6)', z=15.0, name='Dust'):
    """Soft grey puffs rolling out along the surface."""
    return dict(name=name, render='sprite', shape='Puff', align='Unaligned', count=count, life=life,
                pos='float3(cos({ANG}), sin({ANG}), 0) * 30 * {S} + float3(0, 0, %g)' % z,
                vel='(float3(cos({ANG}), sin({ANG}), 0.25) * %g * (0.6 + 0.6 * {R1})) * {S}' % speed,
                drag=3.0, gravity=0.0,
                color='float4((%s).rgb, (%s).a * (1 - {AGE}))' % (color, color),
                size='float2(1, 1) * (%g + %g * {AGE}) * {S}' % (size * 0.5, size),
                rotation='{R4} * 360')


YELLOW = 'float4(1.0, 0.82, 0.05, 1.0)'
WHITE = 'float4(1.0, 1.0, 1.0, 1.0)'

# Sizes went up ~30% on 2026-12-08 together with the camera pull-back (user: the jump effect was hard to see).
SYSTEMS = {
    # Jump: ring at the feet + six streaks shooting up and out + a few twinkles.
    'NS_FR_Jump': dict(loop=False, emitters=[
        # Small camera-facing pop: the flat ring alone is a thin sliver from the chase camera (2026-12-08 test).
        _flash(0.18, 120, z=20.0),
        _ring(0.38, 0.6, 1.5),
        _streaks(6, 0.3, 28, 200, 620, (16, 80)),
        _stars(4, 0.4, 220, 380, 22, -900.0, shape='Twinkle', color=WHITE, name='Twinkles'),
    ]),
    # Landing: bigger ring + streaks skidding out along the ground (C++ scales by fall speed).
    'NS_FR_Land': dict(loop=False, emitters=[
        _ring(0.4, 0.6, 1.6),
        _streaks(10, 0.32, 30, 750, 80, (16, 85), drag=4.0, gravity=0.0),
    ]),
    # Heavy landing extra: comic flash + stars + dust.
    'NS_FR_LandHeavy': dict(loop=False, emitters=[
        _flash(0.28, 210, z=25.0),
        _stars(7, 0.6, 380, 480, 44, -1400.0),
        _dust(12, 0.65, 320, 150),
    ]),
    # Wall jump: flash + ring on the wall + stars and streaks bursting out of the wall plane (+Z = away from wall).
    'NS_FR_WallJump': dict(loop=False, emitters=[
        _flash(0.25, 200, z=10.0, color=MAGENTA),
        _ring(0.3, 0.5, 1.3, z=2.0, color=MAGENTA),
        _stars(8, 0.5, 420, 320, 42, -900.0, z=8.0),
        _streaks(7, 0.28, 20, 600, 240, (16, 80), drag=3.0, gravity=0.0, color=MAGENTA),
    ]),
    # Wall run: ribbon trail from each foot (two components), world space so it stays on the wall, plus twinkles
    # shed behind the foot.
    'NS_FR_WallRunTrail': dict(loop=True, emitters=[
        dict(name='Trail', render='ribbon', shape='Ribbon', rate=60.0, life=0.4, world=True,
             pos='Engine.Owner.Position', vel='float3(0, 0, 0)', drag=0.0, gravity=0.0,
             color='float4({C}.rgb, {C}.a * (1 - {AGE}))',
             width='20 * {S} * (1 - {AGE})'),
        dict(name='Twinkles', render='sprite', shape='Twinkle', align='Unaligned', rate=14.0, life=0.5, world=True,
             pos='Engine.Owner.Position + float3({R0} - 0.5, {R1} - 0.5, {R2} - 0.5) * 30 * {S}',
             vel='float3(({R3} - 0.5) * 80, ({R4} - 0.5) * 80, -60) * {S}', drag=1.0, gravity=0.0,
             color='float4(1, 1, 1, 1 - {AGE})',
             size='float2(1, 1) * 18 * {S} * (1 - {AGE})',
             rotation='{R5} * 90'),
    ]),
    # Slide: sparks spraying up and out from the feet (world space). They keep most of the character's velocity:
    # without it they were left behind the sliding character, below the bottom edge of the follow camera.
    'NS_FR_Slide': dict(loop=True, emitters=[
        dict(name='Sparks', render='sprite', shape='Streak', align='VelocityAligned', rate=70.0, life=0.4, world=True,
             pos='Engine.Owner.Position + float3({R0} - 0.5, {R1} - 0.5, 0) * 40 * {S} + float3(0, 0, 5)',
             vel='Engine.Owner.Velocity * 0.8 + float3(({R2} - 0.5) * 600, ({R3} - 0.5) * 600, 300 + 300 * {R4}) * {S}',
             drag=0.5, gravity=-1500.0,
             color='float4({C}.rgb, {C}.a * (1 - {AGE}))',
             size='float2(12, 50) * {S} * (1 - 0.5 * {AGE})'),
        dict(name='Dust', render='sprite', shape='Puff', align='Unaligned', rate=16.0, life=0.5, world=True,
             pos='Engine.Owner.Position + float3({R0} - 0.5, {R1} - 0.5, 0.2) * 40 * {S}',
             vel='Engine.Owner.Velocity * 0.3 + float3(({R2} - 0.5) * 120, ({R3} - 0.5) * 120, 60) * {S}',
             drag=2.0, gravity=0.0,
             color='float4(0.55, 0.52, 0.5, 0.45 * (1 - {AGE}))',
             size='float2(1, 1) * (40 + 90 * {AGE}) * {S}',
             rotation='{R4} * 360'),
    ]),
    # Climb start: small ring where the foot kicks the wall + streaks out of the wall.
    'NS_FR_ClimbStart': dict(loop=False, emitters=[
        _ring(0.3, 0.35, 0.9, z=2.0),
        _streaks(6, 0.26, 15, 420, 160, (14, 64), drag=3.0, gravity=0.0),
    ]),
    # Climb boost: flash where the hands slap the wall + twinkles + streaks.
    'NS_FR_ClimbBoost': dict(loop=False, emitters=[
        _flash(0.25, 180, z=8.0),
        _stars(6, 0.5, 340, 260, 26, -700.0, shape='Twinkle', z=6.0, name='Twinkles'),
        _streaks(6, 0.26, 15, 520, 180, (16, 72), drag=3.0, gravity=0.0),
    ]),
    # Parapet jump: flash under the feet + ring + streaks thrown up.
    # Spawned 70 cm above the feet (C++ ParapetJumpFXHeight) so it stays on screen; the ring sits back on the parapet.
    'NS_FR_ParapetJump': dict(loop=False, emitters=[
        _flash(0.26, 220, z=15.0),
        _ring(0.34, 0.5, 1.3, z=-67.0),
        _streaks(8, 0.3, 28, 260, 700, (16, 84)),
    ]),
    # Speed burst ("sonic boom"): +Z points backwards, so the ring stands upright around the body and is left behind;
    # streaks fly back and out.
    'NS_FR_SpeedBurst': dict(loop=False, emitters=[
        _ring(0.35, 0.9, 1.4, z=-10.0),
        _ring(0.3, 0.5, 0.9, z=-60.0, color=WHITE, name='InnerRing'),
        _streaks(10, 0.3, 45, 260, 650, (14, 90), drag=3.0, gravity=0.0),
    ]),
    # Fall impact on the street: dust only, no cartoon decoration (the run is lost).
    'NS_FR_FallImpact': dict(loop=False, emitters=[
        _dust(16, 0.9, 420, 220, color='float4(0.5, 0.48, 0.45, 0.7)'),
    ]),
    # Respawn: ring rising up the body + twinkles fountaining out.
    'NS_FR_Respawn': dict(loop=False, emitters=[
        dict(name='Ring', render='mesh', shape='Ring', count=1, life=0.55,
             pos='float3(0, 0, 3)', vel='float3(0, 0, 330)', drag=0.0, gravity=0.0,
             color='float4({C}.rgb, {C}.a * %s)' % FADE,
             scale='(0.9 - 0.4 * {AGE}) * {S} * float3(1, 1, 1)'),
        _stars(10, 0.7, 160, 520, 24, -800.0, shape='Twinkle', z=20.0, name='Twinkles'),
    ]),
    # Bonus pickup: flash + stars around the body.
    'NS_FR_Bonus': dict(loop=False, emitters=[
        _flash(0.25, 170, z=0.0),
        _stars(9, 0.6, 420, 250, 34, -600.0, z=0.0),
        _stars(6, 0.5, 260, 300, 20, -400.0, shape='Twinkle', color=WHITE, z=0.0, name='Twinkles'),
    ]),
}


def _sys_ref(name):
    return {'refPath': '%s%s.%s' % (FX_DIR, name, name)}


def _type(path):
    return {'classStructOrEnum': {'refPath': path}, 'bIsStatic': False}


def _hlsl(expr):
    return {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'},
            'value': {'hlslExpression': _expand(expr)}}


def _float(v):
    return {'struct': {'refPath': '/Script/Niagara.NiagaraFloat'}, 'value': {'value': float(v)}}


def _int(v):
    return {'struct': {'refPath': '/Script/Niagara.NiagaraInt32'}, 'value': {'value': int(v)}}


def _enum(enum_path, name):
    return {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum'},
            'value': {'enum': {'refPath': enum_path}, 'enumName': name}}


# Niagara parameter types used by the Set Parameters modules: (type path, placeholder default value).
_PARAM_TYPES = {
    'Particles.Position': ('/Script/Niagara.NiagaraPosition', {'x': 0, 'y': 0, 'z': 0}),
    'Particles.Velocity': ('/Script/CoreUObject.Vector3f', {'x': 0, 'y': 0, 'z': 0}),
    'Particles.Color': ('/Script/CoreUObject.LinearColor', {'r': 1, 'g': 1, 'b': 1, 'a': 1}),
    'Particles.SpriteSize': ('/Script/CoreUObject.Vector2f', {'x': 10, 'y': 10}),
    'Particles.SpriteRotation': ('/Script/Niagara.NiagaraFloat', {'value': 0}),
    'Particles.Scale': ('/Script/CoreUObject.Vector3f', {'x': 1, 'y': 1, 'z': 1}),
    'Particles.RibbonWidth': ('/Script/Niagara.NiagaraFloat', {'value': 10}),
}


async def _set_input(system, emitter, script, module, input_name, data):
    return await call_tool(NS + 'SetStackInputData', stackInputRef={
        'system': system, 'emitterName': emitter, 'scriptName': script, 'moduleName': module,
        'inputNameStack': [input_name]}, inputData=data)


async def _add_set_params(system, emitter, script, values):
    """Adds a Set Parameters module to `script` and sets each parameter to an HLSL expression."""
    params = []
    for name in values:
        tpath, default = _PARAM_TYPES[name]
        params.append({'variable': {'name': name, 'type': _type(tpath)},
                       'defaultValue': {'struct': {'refPath': tpath}, 'value': default}})
    module = await call_tool(NS + 'AddSetParametersModule', moduleLocationRef={
        'system': system, 'emitterName': emitter, 'scriptName': script}, parameters=params)
    for name, expr in values.items():
        await _set_input(system, emitter, script, module['moduleName'], name, _hlsl(expr))
    return module['moduleName']


def _set_param_values(spec):
    """Set Parameters values of one emitter row: script name -> {parameter: expression}."""
    update = {'Particles.Color': spec['color']}
    for key, param in (('size', 'Particles.SpriteSize'), ('scale', 'Particles.Scale'),
                       ('width', 'Particles.RibbonWidth'), ('rotation', 'Particles.SpriteRotation')):
        if key in spec:
            update[param] = spec[key]
    return {'ParticleSpawnScript': {'Particles.Position': spec['pos'], 'Particles.Velocity': spec['vel']},
            'ParticleUpdateScript': update}


async def _refresh_set_params(system, spec):
    """Sets every Set Parameters expression a second time and toggles the module off and on.

    The first expression written into a freshly added Set Parameters module did not reach the compiled script: the
    simulation kept the previous bytecode (white particles, template sizes, no velocity) while the stack showed the
    new expressions and the compile state said up to date. Writing the expressions again and toggling the module
    forces a real recompile (checked with fx.DumpParticleData)."""
    name = spec['name']
    topology = await call_tool(NS + 'GetEmitterTopology', emitterRef={'system': system, 'emitterName': name})
    values = _set_param_values(spec)
    for script, key in (('ParticleSpawnScript', 'particleSpawnScript'), ('ParticleUpdateScript', 'particleUpdateScript')):
        for module in topology[key]['modules']:
            if not module['bIsSetParametersModule']:
                continue
            for param, expr in values[script].items():
                await _set_input(system, name, script, module['moduleName'], param, _hlsl(expr))
            for enabled in (False, True):
                await call_tool(NS + 'SetModuleEnabled', moduleRef={'system': system, 'emitterName': name,
                                                                    'scriptName': script,
                                                                    'moduleName': module['moduleName']},
                                bEnabled=enabled)


async def _set_renderer(system, emitter, index, values):
    await call_tool(NS + 'SetRendererData', rendererRef={'system': system, 'emitterName': emitter,
                                                         'rendererIndex': index},
                    rendererData={'propertyValues': json.dumps(values)})


async def _build_emitter(system, spec, loop):
    name = spec['name']
    await call_tool(NS + 'AddEmitter', system=system, templateEmitter={'refPath': TEMPLATE_EMITTER},
                    emitterName=name)
    await call_tool(NS + 'SetEmitterData', emitterRef={'system': system, 'emitterName': name},
                    emitterData={'propertyValues': json.dumps({'bLocalSpace': not spec.get('world', False)})})
    for module in TEMPLATE_DISABLE:
        await call_tool(NS + 'SetModuleEnabled', moduleRef={'system': system, 'emitterName': name,
                                                            'scriptName': 'ParticleSpawnScript' if module in (
                                                                'ShapeLocation', 'AddVelocity') else
                                                            'ParticleUpdateScript', 'moduleName': module},
                        bEnabled=False)

    # Spawning: one burst, or a steady rate while active (continuous emitters loop until the component deactivates).
    if loop:
        await _set_input(system, name, 'EmitterUpdateScript', 'EmitterState', 'Loop Behavior',
                         _enum('/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions',
                               'ENiagara_EmitterStateOptions::NewEnumerator0'))
        await call_tool(NS + 'SetModuleEnabled', moduleRef={'system': system, 'emitterName': name,
                                                            'scriptName': 'EmitterUpdateScript',
                                                            'moduleName': 'SpawnBurst_Instantaneous'}, bEnabled=False)
        rate = await call_tool(NS + 'AddModule', moduleLocationRef={'system': system, 'emitterName': name,
                                                                    'scriptName': 'EmitterUpdateScript'},
                               moduleAsset={'refPath': SPAWN_RATE_MODULE})
        await _set_input(system, name, 'EmitterUpdateScript', rate['moduleName'], 'SpawnRate', _float(spec['rate']))
    else:
        await _set_input(system, name, 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', 'Spawn Count',
                         _int(spec['count']))

    # Lifetime (template is Random min..max: give both the same value).
    for input_name in ('Lifetime Min', 'Lifetime Max'):
        await _set_input(system, name, 'ParticleSpawnScript', 'InitializeParticle', input_name, _float(spec['life']))
    await _set_input(system, name, 'ParticleUpdateScript', 'GravityForce', 'Gravity',
                     _hlsl('float3(0, 0, %g)' % spec.get('gravity', 0.0)))
    await _set_input(system, name, 'ParticleUpdateScript', 'Drag', 'Drag', _float(spec.get('drag', 0.0)))

    values = _set_param_values(spec)
    await _add_set_params(system, name, 'ParticleSpawnScript', values['ParticleSpawnScript'])
    await _add_set_params(system, name, 'ParticleUpdateScript', values['ParticleUpdateScript'])

    material = {'refPath': '%s.%s' % (_material_path(spec['shape']), 'M_FR_FX_' + spec['shape'])}
    render = spec['render']
    if render == 'sprite':
        await _set_renderer(system, name, 0, {'Material': material, 'Alignment': spec.get('align', 'Unaligned'),
                                              'bCastShadows': False})
        return
    await call_tool(NS + 'RemoveRenderer', rendererRef={'system': system, 'emitterName': name, 'rendererIndex': 0})
    cls = {'mesh': 'NiagaraMeshRendererProperties', 'ribbon': 'NiagaraRibbonRendererProperties'}[render]
    added = await call_tool(NS + 'AddRenderer', newRendererLocation={'system': system, 'emitterName': name},
                            rendererClass={'refPath': '/Script/Niagara.' + cls})
    index = added['rendererIndex']
    if render == 'mesh':
        # OverrideMaterials is gated by bOverrideMaterials, so it has to be set in a second call.
        await _set_renderer(system, name, index, {
            'Meshes': [{'mesh': {'refPath': PLANE_MESH}, 'scale': {'x': 1, 'y': 1, 'z': 1}}],
            'bOverrideMaterials': True, 'bCastShadows': False})
        await _set_renderer(system, name, index, {'OverrideMaterials': [{'explicitMat': material}]})
    else:
        await _set_renderer(system, name, index, {'Material': material, 'bCastShadows': False})


async def build_system(name):
    """Creates NS_FR_<name> (or empties the existing one) and adds the emitters from SYSTEMS."""
    cfg = SYSTEMS[name]
    system = _sys_ref(name)
    if unreal.EditorAssetLibrary.does_asset_exist(FX_DIR + name):
        summary = await call_tool(NS + 'GetSystemSummary', system=system)
        for emitter in summary['emitters']:
            await call_tool(NS + 'RemoveEmitter', emitterRef={'system': system, 'emitterName': emitter['emitterName']})
    else:
        await call_tool(NS + 'CreateNiagaraSystem', assetName=name, assetPath=FX_DIR.rstrip('/'),
                        templateSystem={'refPath': TEMPLATE_SYSTEM})
        summary = await call_tool(NS + 'GetSystemSummary', system=system)
        for emitter in summary['emitters']:
            await call_tool(NS + 'RemoveEmitter', emitterRef={'system': system, 'emitterName': emitter['emitterName']})
    await call_tool(NS + 'AddUserVariables', system=system, variablesToAdd=[
        {'name': 'User.Color', 'type': _type('/Script/CoreUObject.LinearColor'),
         'defaultValue': {'struct': {'refPath': '/Script/CoreUObject.LinearColor'},
                          'value': dict(zip('rgba', PALETTE['cyan']))}},
        {'name': 'User.Scale', 'type': _type('/Script/Niagara.NiagaraFloat'),
         'defaultValue': {'struct': {'refPath': '/Script/Niagara.NiagaraFloat'}, 'value': {'value': 1.0}}}])
    for spec in cfg['emitters']:
        await _build_emitter(system, spec, cfg['loop'])
    for spec in cfg['emitters']:
        await _refresh_set_params(system, spec)
    return system


async def wait_compiled(name, timeout=60):
    import asyncio
    state = None
    for _ in range(timeout):
        state = await call_tool(NS + 'GetSystemCompileState', system=_sys_ref(name))
        if not state['bIsCompiling'] and not state['bIsStale']:
            break
        await asyncio.sleep(1)
    errors = [s for s in state['scripts'] if s['errorSummary'] or s['compileEvents']]
    return state['bHasErrors'], errors


async def build_systems(names=None):
    report = {}
    for name in names or SYSTEMS:
        await build_system(name)
        await wait_compiled(name)
        # The refresh inside build_system still left some emitters on the old bytecode (2026-12-08: 6 of 36, always
        # streaks or dust, different ones each build). A second refresh once the first compile has finished fixed
        # all of them. Check in PIE with Tools/FX/check_fx.py.
        for spec in SYSTEMS[name]['emitters']:
            await _refresh_set_params(_sys_ref(name), spec)
        has_errors, errors = await wait_compiled(name)
        unreal.EditorAssetLibrary.save_asset(FX_DIR + name, False)
        report[name] = 'ERROR %s' % json.dumps(errors)[:800] if has_errors else 'ok'
    return report


# ---------------------------------------------------------------------------------------------------------------
# DA_FX (UFRFXSet): event -> (system, palette colour, scale)
# ---------------------------------------------------------------------------------------------------------------
FX = {
    'jump': ('NS_FR_Jump', 'cyan', 1.0),
    'land': ('NS_FR_Land', 'cyan', 1.0),
    'land_heavy': ('NS_FR_LandHeavy', 'yellow', 1.0),
    'wall_run_trail': ('NS_FR_WallRunTrail', 'magenta', 1.0),
    'wall_jump': ('NS_FR_WallJump', 'yellow', 1.0),
    'slide': ('NS_FR_Slide', 'cyan', 1.0),
    'climb_start': ('NS_FR_ClimbStart', 'lime', 1.0),
    'climb_boost': ('NS_FR_ClimbBoost', 'lime', 1.0),
    'parapet_jump': ('NS_FR_ParapetJump', 'cyan', 1.0),
    'speed_burst': ('NS_FR_SpeedBurst', 'yellow', 1.0),
    'fall_impact': ('NS_FR_FallImpact', 'dust', 1.0),
    'respawn': ('NS_FR_Respawn', 'cyan', 1.0),
    'bonus': ('NS_FR_Bonus', 'lime', 1.0),
}
# Landing thresholds (fall speed, cm/s) and the ring size at LandMaxSpeed.
FX_SETTINGS = dict(land_min_speed=600.0, land_heavy_speed=900.0, land_max_speed=1800.0, land_max_scale=1.8)


def build_fx_set():
    eal = unreal.EditorAssetLibrary
    if eal.does_asset_exist(DA_PATH):
        ds = eal.load_asset(DA_PATH)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.FRFXSet)
        folder, name = DA_PATH.rsplit('/', 1)
        ds = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.FRFXSet, factory)
    if not isinstance(ds, unreal.FRFXSet):
        raise RuntimeError('DA_FX is not an FRFXSet')
    for prop, (system, color, scale) in FX.items():
        # Start from the stored cue so the comic fields build_comic.py writes (ComicCut/HitStop/FOVPunch) survive.
        cue = ds.get_editor_property(prop)
        cue.set_editor_property('system', eal.load_asset(FX_DIR + system))
        cue.set_editor_property('color', unreal.LinearColor(*PALETTE[color]))
        cue.set_editor_property('scale', scale)
        ds.set_editor_property(prop, cue)
    for prop, value in FX_SETTINGS.items():
        ds.set_editor_property(prop, value)
    eal.save_asset(DA_PATH, False)
    return ds


async def repair(bad):
    """Refreshes the Set Parameters of the emitters check_fx.check() reported as BAD: {system: [emitter, ...]}.
    Stop PIE first."""
    for name, emitters in bad.items():
        for spec in SYSTEMS[name]['emitters']:
            if spec['name'] in emitters:
                await _refresh_set_params(_sys_ref(name), spec)
        await wait_compiled(name)
        unreal.EditorAssetLibrary.save_asset(FX_DIR + name, False)


async def build_all():
    """Materials -> Niagara systems -> DA_FX. Returns the per-system compile report."""
    build_materials()
    report = await build_systems()
    build_fx_set()
    return report
