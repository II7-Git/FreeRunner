# L_FR_Course01 builder (run inside the Unreal Editor via MCP execute_python).
# Creates the level base and district 1 ("start street", brownstone rooftops) from the building/prop kits.
# Coordinates: course runs along +X from the start roof at X=0. Units are cm. Roof heights are absolute Z.
# Re-running build_district1() deletes actors in the "Course01/D1" folder and rebuilds them (build_base(): "Course01/Base").
#
# District 1 v2 (2026-12-01): irregular brownstone rows, roofs 19~27m, height changes crossed by ramp planks,
# two launch pads (tall structures you climb to jump a gap that is too long from the roof itself), and a seeded
# decor scatter that fills every roof outside the route lanes.
import math
import random
import zlib

import unreal

LEVEL = '/Game/FreeRunner/Maps/L_FR_Course01'
GAME_MODE = '/Game/FreeRunner/Blueprints/GM_FR.GM_FR_C'
LEVEL_VISUALS = '/Game/Levels/LevelPrototyping/LevelVisuals.LevelVisuals_C'
BODY_BLOCK = '/Game/Levels/LevelPrototyping/LevelBlock.LevelBlock_C'

T = unreal.FRRooftopPropType
ROLE = unreal.FRRooftopRole
CONCEPT = unreal.FRBuildingConcept

SCATTER_SEED = 1201          # change to reroll every roof's decor
SCATTER_CLEARANCE = 80       # min gap between objects (cm), so the 35cm capsule never wedges between them
SCATTER_EDGE_INSET = 120     # keep decor off roof edges (parapet + landing room)
SCATTER_DENSITY = 100000     # roof area (cm^2) per decor object
SCATTER_MIN, SCATTER_MAX = 3, 16


def side_parapets(h, faces=('pos_y', 'neg_y')):
    return {f: (h, 20) for f in faces}


# ---- District 1 buildings ----------------------------------------------------------------------
# (label, x0, y0, size_x, size_y, roof_z, parapets, role, respawn_ratio, concept)
BS = CONCEPT.BROWNSTONE
D1_BUILDINGS = [
    ('D1_Start',  0,     -1000, 2000, 2000, 2000, {'neg_x': (100, 20), 'pos_y': (100, 20), 'neg_y': (100, 20)}, ROLE.START, (0.3, 0.5), BS),
    ('D1_StartW', 0,     1000,  900,  500,  2150, side_parapets(110, ('pos_y', 'neg_x')), ROLE.NORMAL, (0.5, 0.5), BS),
    # Row A: divider hurdle -> +150 mantle -> ramp up 300 -> 5m alley gap dropping 350
    ('D1_A1',     2000,  -900,  900,  1600, 2000, side_parapets(110), ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_A1W',    2000,  700,   900,  500,  2300, side_parapets(100, ('pos_y',)), ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_A2',     2900,  -700,  800,  1600, 2150, side_parapets(90), ROLE.NORMAL, (0.3, 0.5), BS),
    ('D1_A3',     3700,  -900,  800,  1700, 2450, side_parapets(120), ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_A3W',    3700,  -1300, 800,  400,  2250, side_parapets(100, ('neg_y',)), ROLE.NORMAL, (0.5, 0.5), BS),
    # Row B: duct slide, then a ramp onto the B3 stairhouse = launch pad for the hard branch
    ('D1_B1',     5000,  -800,  1400, 1500, 2100, side_parapets(100), ROLE.NORMAL, (0.3, 0.5), BS),
    ('D1_B1W',    5000,  700,   800,  500,  2400, side_parapets(110, ('pos_y',)), ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_B2',     6400,  -700,  800,  1500, 2100, side_parapets(120), ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_B3',     7200,  -800,  800,  1600, 2100, side_parapets(110, ('pos_y',)), ROLE.NORMAL, (0.3, 0.5), BS),   # south face = safe-branch jump
    # Safe branch (south): 3m gaps, a 100cm step
    ('D1_S1',     7000,  -2900, 1800, 1800, 1900, {'neg_y': (100, 20)}, ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_S2',     9100,  -2900, 2000, 1800, 2000, {'neg_y': (100, 20)}, ROLE.NORMAL, (0.5, 0.5), BS),
    # Hard branch (east): 8m gap only reachable from the B3 launch pad, then 5m gap + 100 step
    ('D1_H1',     8800,  -500,  1000, 1000, 2100, {}, ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_H2',     10300, -600,  800,  1200, 2200, {}, ROLE.NORMAL, (0.5, 0.5), BS),
    # Merge roof 1 (pre-war apartment preview): ramp onto a 300 roof deck, jump to the higher C row
    ('D1_M1',     11500, -2900, 2400, 4000, 2000, side_parapets(100), ROLE.NORMAL, (0.2, 0.7), CONCEPT.PREWAR_APARTMENT),
    # Row C: duct slide, drop, ramp up 300, bench, water-tank launch (optional bonus), 6m gap, +150 mantle, bench
    ('D1_C1',     14300, -800,  1300, 1600, 2300, side_parapets(90), ROLE.NORMAL, (0.3, 0.5), BS),
    ('D1_C1W',    14300, 800,   700,  500,  2450, side_parapets(100, ('pos_y',)), ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_C2',     15600, -900,  1300, 1600, 2200, side_parapets(120), ROLE.NORMAL, (0.3, 0.5), BS),
    ('D1_C3',     16900, -800,  1300, 1700, 2500, side_parapets(100), ROLE.NORMAL, (0.3, 0.5), BS),
    ('D1_C3W',    16900, -1300, 700,  500,  2700, side_parapets(110, ('neg_y',)), ROLE.NORMAL, (0.5, 0.5), BS),
    ('D1_C4',     18800, -700,  1400, 1500, 2200, side_parapets(110), ROLE.NORMAL, (0.3, 0.5), BS),
    ('D1_C5',     20200, -800,  1300, 1600, 2350, side_parapets(90), ROLE.NORMAL, (0.3, 0.5), BS),
    ('D1_C5W',    20800, 800,   700,  500,  2200, side_parapets(100, ('pos_y',)), ROLE.NORMAL, (0.5, 0.5), BS),
    # Merge roof 2 = end of district 1 (office preview)
    ('D1_M2',     21900, -1500, 3000, 3000, 2100, side_parapets(100), ROLE.NORMAL, (0.2, 0.5), CONCEPT.OFFICE),
]

# ---- Route props (hand placed, the run depends on them) ----------------------------------------
# (label, type, x, y, roof_z, yaw, size_override(x,y,z) or None). Prop origin = min-X/min-Y corner on the roof.
# Ramp: size = (horizontal run, width, rise); it climbs toward +X (yaw 0). Route ramps are 300~400 wide so a runner
# that drifts sideways still lands on them (a 250 ramp was missed in PIE).
D1_PROPS = [
    ('D1P_StartBench',   T.ROOF_BENCH,   1300, -400, 2000, 90, None),
    ('D1P_A1Divider',    T.LOW_WALL,     2000, -800, 2000, 90, (1500, 0, 0)),
    ('D1P_A2Ramp',       T.RAMP,         3100, -400, 2150, 0,  (600, 800, 300)),     # A2 2150 -> A3 2450 (27 deg); wide: the mantle just before it can shift the runner 2~4m sideways
    ('D1P_B1Duct',       T.DUCT,         6000, -800, 2100, 90, (1500, 0, 0)),
    ('D1P_B2Ramp',       T.RAMP,         6900, -150, 2100, 0,  (700, 300, 350)),     # up onto the launch pad (27 deg)
    ('D1P_B3Pad',        T.STAIRHOUSE,   7600, -150, 2100, 0,  (400, 300, 350)),     # launch pad, flush with B3's east edge
    ('D1P_B2Tank',       T.WATER_TANK,   6500, 250,  2100, 0,  None),                # landmark
    ('D1P_S1PlanterBox', T.PLANTER_BOX,  8150, -2200, 1900, 90, (600, 0, 0)),
    ('D1P_S2Bench',      T.ROOF_BENCH,   9600, -2000, 2000, 90, (800, 0, 0)),
    ('D1P_M1Ramp',       T.RAMP,         12500, -200, 2000, 0, (800, 400, 300)),     # 21 deg
    ('D1P_M1Deck',       T.CUSTOM,       13300, -400, 2000, 0, None),                # roof deck 600x800x300 (see D1_CUSTOM)
    ('D1P_M1Stair',      T.STAIRHOUSE,   12700, 400,  2000, 0, None),
    ('D1P_M1Machine',    T.MACHINE_ROOM, 11700, 600,  2000, 0, None),
    ('D1P_M1Tank',       T.WATER_TANK,   12900, -2400, 2000, 0, None),
    ('D1P_C1Duct',       T.DUCT,         15050, -800, 2300, 90, (1600, 0, 0)),
    ('D1P_C2Ramp',       T.RAMP,         16000, -200, 2200, 0, (900, 400, 300)),     # 18 deg
    ('D1P_C3Bench',      T.ROOF_BENCH,   17400, -500, 2500, 90, (800, 0, 0)),
    # Optional tank launch on C3: ramp -> 300 deck -> 200 climb -> 500 tank top -> jump C4 through the bonus
    ('D1P_C3TankRamp',   T.RAMP,         17000, 380, 2500, 0,  (600, 250, 300)),
    ('D1P_C3TankDeck',   T.CUSTOM,       17600, 350, 2500, 0,  None),                # 300x300x300 (see D1_CUSTOM)
    ('D1P_C3Tank',       T.WATER_TANK,   17900, 350, 2500, 0,  (0, 0, 500)),         # top at +500, flush with C3's east edge
    ('D1P_C5Bench',      T.ROOF_BENCH,   20900, -400, 2350, 90, (800, 0, 0)),
    ('D1P_M2Machine',    T.MACHINE_ROOM, 23500, -500, 2100, 0, None),
]
# Custom props: label -> (size, traversable, allow wall action)
D1_CUSTOM = {
    'D1P_M1Deck':     ((600, 800, 300), True, False),
    'D1P_C3TankDeck': ((300, 300, 300), True, False),
}

D1_BONUS = [
    ('D1_BonusH1', 9300, 0, 2100 + 120),
    ('D1_BonusH2', 10700, 0, 2200 + 120),
    ('D1_BonusC3Tank', 18500, 500, 3050),   # only on the arc from the C3 tank top (roof-edge jumps peak about 2625)
]
D1_DEBUG_TP = [(1, 'D1 START', 600, 0, 2000), (2, 'D1 BRANCH', 6600, 0, 2100), (3, 'D1 MERGE1', 12000, -1000, 2000), (4, 'D1 END', 22500, 0, 2100)]

# ---- Decor scatter ----------------------------------------------------------------------------
# Route lanes the scatter must keep clear: (x0, x1, y0, y1).
D1_LANES = [
    (0, 25000, -350, 350),             # hard lane along y = 0 (row houses, H roofs, M1, M2)
    (6300, 7800, -800, -300),          # safe branch: B2/B3 south half
    (7000, 8800, -1500, -1100),        # S1 entry from the north
    (7000, 11100, -2300, -1500),       # S1/S2 lane along y = -1900
    (11500, 12100, -2300, -1300),      # M1 diagonal (safe merge) ...
    (11900, 12600, -1500, -200),
    (17000, 18200, 300, 700),          # C3 tank route
]
DEFAULT_SIZE = {
    T.CHIMNEY: (80, 80, 180), T.PLANTER: (60, 60, 60), T.PLANTER_BOX: (200, 50, 75), T.SKYLIGHT: (150, 100, 40),
    T.ROOF_HATCH: (100, 100, 60), T.VENT_PIPE: (30, 30, 120), T.CLOTHESLINE_POSTS: (400, 10, 200),
    T.AC_UNIT: (200, 120, 130), T.ROOF_BENCH: (200, 50, 75), T.EXHAUST_FAN: (100, 100, 80), T.MATERIAL_PILE: (200, 150, 120),
}
PALETTE = {
    BS: [(T.CHIMNEY, 4), (T.PLANTER, 4), (T.PLANTER_BOX, 2), (T.SKYLIGHT, 2), (T.ROOF_HATCH, 1), (T.VENT_PIPE, 3),
         (T.CLOTHESLINE_POSTS, 1), (T.AC_UNIT, 2), (T.ROOF_BENCH, 1)],
    CONCEPT.PREWAR_APARTMENT: [(T.AC_UNIT, 3), (T.ROOF_HATCH, 2), (T.VENT_PIPE, 3), (T.EXHAUST_FAN, 2), (T.CHIMNEY, 2), (T.SKYLIGHT, 1)],
    CONCEPT.OFFICE: [(T.AC_UNIT, 5), (T.EXHAUST_FAN, 4), (T.VENT_PIPE, 3), (T.ROOF_HATCH, 1)],
}

# Goal placeholder (unreachable for now): tall tower straight ahead from the start roof.
GOAL_TOWER = ('Goal_TowerPlaceholder', 45000, -1500, 3000, 3000, 9000)


def _spawn(cls, loc, rot=(0, 0, 0)):
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    return sub.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(*rot))


def _rebuild(actor, loc):
    # Moving the actor reruns its construction script so kit actors reassemble with the new values.
    actor.set_actor_location(unreal.Vector(loc[0], loc[1], loc[2] + 1), False, False)
    actor.set_actor_location(unreal.Vector(*loc), False, False)


def building(label, x0, y0, sx, sy, roof, parapets, role, ratio, concept=BS, folder='Course01/D1/Buildings', zone=True):
    a = _spawn(unreal.FRBuilding, (x0, y0, 0))
    a.set_actor_label(label); a.set_folder_path(folder)
    a.set_editor_property('footprint', unreal.Vector2D(sx, sy))
    a.set_editor_property('roof_height', float(roof))
    a.set_editor_property('concept', concept)
    a.set_editor_property('has_rooftop_zone', zone)
    a.set_editor_property('rooftop_role', role)
    a.set_editor_property('respawn_point_ratio', unreal.Vector2D(*ratio))
    for side, (h, t) in parapets.items():
        p = unreal.FRParapetSide(); p.set_editor_property('enabled', True); p.set_editor_property('height', float(h)); p.set_editor_property('thickness', float(t))
        a.set_editor_property('parapet_' + side, p)
    _rebuild(a, (x0, y0, 0))
    return a


def prop(label, ptype, x, y, z, yaw, size, folder, custom=None):
    a = _spawn(unreal.FRRooftopProp, (x, y, z), (0, 0, yaw))
    a.set_actor_label(label); a.set_folder_path(folder)
    a.set_editor_property('prop_type', ptype)
    if size:
        a.set_editor_property('size_override', unreal.Vector(*[float(v) for v in size]))
    if custom:
        csize, trav, wall = custom
        a.set_editor_property('custom_size', unreal.Vector(*[float(v) for v in csize]))
        a.set_editor_property('custom_traversable', trav)
        a.set_editor_property('custom_allow_wall_action', wall)
    _rebuild(a, (x, y, z))
    return a


def clear_folder(prefix):
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in list(sub.get_all_level_actors()):
        if str(a.get_folder_path()).startswith(prefix):
            sub.destroy_actor(a)


def tune_visuals(lv=None):
    # The sample fog (density 0.2, no height falloff) hides buildings a few hundred metres away, which breaks the
    # "goal tower visible from the start" rule. Thin it out and let it fall off with height.
    if lv is None:
        lv = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if a.get_actor_label() == 'LevelVisuals'][0]
    for fog in lv.get_components_by_class(unreal.ExponentialHeightFogComponent):
        fog.set_editor_property('fog_density', 0.02)
        fog.set_editor_property('fog_height_falloff', 0.05)
        fog.set_editor_property('start_distance', 3000.0)


def build_base():
    clear_folder('Course01/Base')
    world = unreal.EditorLevelLibrary.get_editor_world()
    ws = world.get_world_settings()
    ws.set_editor_property('default_game_mode', unreal.load_class(None, GAME_MODE))
    ws.set_editor_property('kill_z', -1000.0)
    lv = _spawn(unreal.load_class(None, LEVEL_VISUALS), (0, 0, 0)); lv.set_actor_label('LevelVisuals'); lv.set_folder_path('Course01/Base')
    # Narrow alleys are dark with the sample sky light (lower hemisphere black). Light the lower hemisphere a bit.
    for sky in lv.get_components_by_class(unreal.SkyLightComponent):
        sky.set_editor_property('lower_hemisphere_is_black', False)
        sky.set_editor_property('intensity', 3.0)
    tune_visuals(lv)
    floor = _spawn(unreal.load_class(None, BODY_BLOCK), (-5000, -25000, -100))
    floor.set_actor_scale3d(unreal.Vector(650, 500, 1)); floor.set_actor_label('Street_Floor'); floor.set_folder_path('Course01/Base')
    fall = _spawn(unreal.FRFallVolume, (27500, 0, 300))
    fall.set_actor_scale3d(unreal.Vector(32.5, 25.0, 1.0)); fall.set_actor_label('FallVolume_StreetFloor'); fall.set_folder_path('Course01/Base')
    ps = _spawn(unreal.PlayerStart, (600, 0, 2000 + 92)); ps.set_actor_label('PlayerStart'); ps.set_folder_path('Course01/Base')
    g = GOAL_TOWER
    building(g[0], g[1], g[2], g[3], g[4], g[5], {'pos_x': (120, 20), 'neg_x': (120, 20), 'pos_y': (120, 20), 'neg_y': (120, 20)}, ROLE.GOAL, (0.5, 0.5), CONCEPT.TOWER, folder='Course01/Base')


# ---- scatter helpers ----
def _footprint(x, y, yaw, sx, sy):
    """AABB (x0, x1, y0, y1) of a prop rotated by yaw around its min corner."""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    pts = [(x + px * c - py * s, y + px * s + py * c) for px, py in ((0, 0), (sx, 0), (0, sy), (sx, sy))]
    return (min(p[0] for p in pts), max(p[0] for p in pts), min(p[1] for p in pts), max(p[1] for p in pts))


def _overlap(a, b, margin=0.0):
    return a[0] < b[1] + margin and b[0] < a[1] + margin and a[2] < b[3] + margin and b[2] < a[3] + margin


def _route_footprints():
    out = []
    for label, ptype, x, y, z, yaw, size in D1_PROPS:
        if label in D1_CUSTOM:
            sx, sy, _ = D1_CUSTOM[label][0]
        else:
            d = DEFAULT_SIZE.get(ptype)
            base = {T.LOW_WALL: (300, 20), T.DUCT: (400, 80), T.WATER_TANK: (300, 300), T.STAIRHOUSE: (400, 300),
                    T.MACHINE_ROOM: (600, 400), T.RAMP: (600, 200), T.ROOF_BENCH: (200, 50), T.PLANTER_BOX: (200, 50)}.get(ptype, (d[0], d[1]) if d else (200, 200))
            sx = size[0] if size and size[0] else base[0]
            sy = size[1] if size and size[1] else base[1]
        out.append(_footprint(x, y, yaw, sx, sy))
    return out


def scatter_decor(folder='Course01/D1/Decor'):
    """Seeded scatter: every roof gets decor from its concept palette, outside lanes, route props and roof edges."""
    blocked = [(l[0], l[1], l[2], l[3]) for l in D1_LANES] + _route_footprints()
    placed = 0
    for b in D1_BUILDINGS:
        label, x0, y0, sx, sy, roof, _, _, _, concept = b
        rng = random.Random(SCATTER_SEED + zlib.crc32(label.encode()))
        palette = PALETTE.get(concept, PALETTE[BS])
        types = [t for t, w in palette for _ in range(w)]
        count = max(SCATTER_MIN, min(SCATTER_MAX, int(sx * sy / SCATTER_DENSITY)))
        inner = (x0 + SCATTER_EDGE_INSET, x0 + sx - SCATTER_EDGE_INSET, y0 + SCATTER_EDGE_INSET, y0 + sy - SCATTER_EDGE_INSET)
        mine = []
        for i in range(count):
            for attempt in range(40):
                ptype = rng.choice(types)
                dx, dy, dz = DEFAULT_SIZE[ptype]
                k = rng.uniform(0.8, 1.2)
                size = (round(dx * k), round(dy * rng.uniform(0.8, 1.2)), round(dz * rng.uniform(0.85, 1.15)))
                yaw = rng.choice((0, 90, 180, 270)) + rng.uniform(-12, 12)
                x = rng.uniform(inner[0], inner[1]); y = rng.uniform(inner[2], inner[3])
                fp = _footprint(x, y, yaw, size[0], size[1])
                if fp[0] < inner[0] or fp[1] > inner[1] or fp[2] < inner[2] or fp[3] > inner[3]:
                    continue
                if any(_overlap(fp, o, SCATTER_CLEARANCE) for o in blocked + mine):
                    continue
                prop('%sD%02d' % (label.replace('D1_', 'D1D_'), i), ptype, round(x), round(y), roof, round(yaw, 1), size, folder)
                mine.append(fp); placed += 1
                break
        blocked += mine
    return placed


def build_district1():
    clear_folder('Course01/D1')
    for b in D1_BUILDINGS:
        building(*b)
    for p in D1_PROPS:
        prop(*p, folder='Course01/D1/Props', custom=D1_CUSTOM.get(p[0]))
    decor = scatter_decor()
    for label, x, y, z in D1_BONUS:
        a = _spawn(unreal.FRTimeBonusPickup, (x, y, z)); a.set_actor_label(label); a.set_folder_path('Course01/D1/Bonus')
    for slot, text, x, y, z in D1_DEBUG_TP:
        a = _spawn(unreal.FRDebugTeleportPoint, (x, y, z)); a.set_actor_label('DebugTP_%d' % slot); a.set_folder_path('Course01/D1/DebugTeleport')
        a.set_editor_property('slot_index', slot); a.set_editor_property('label', text)
    return {'buildings': len(D1_BUILDINGS), 'route_props': len(D1_PROPS), 'decor': decor}
