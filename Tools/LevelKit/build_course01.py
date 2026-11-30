# L_FR_Course01 builder (run inside the Unreal Editor via MCP execute_python).
# Creates the level base and district 1 ("start street", brownstone rooftops) from the building/prop kits.
# Coordinates: course runs along +X from the start roof at X=0. Units are cm. Roof heights are absolute Z.
# Re-running deletes actors in the "Course01/D1" and "Course01/Base" folders and rebuilds them.
import unreal

LEVEL = '/Game/FreeRunner/Maps/L_FR_Course01'
GAME_MODE = '/Game/FreeRunner/Blueprints/GM_FR.GM_FR_C'
LEVEL_VISUALS = '/Game/Levels/LevelPrototyping/LevelVisuals.LevelVisuals_C'
BODY_BLOCK = '/Game/Levels/LevelPrototyping/LevelBlock.LevelBlock_C'

T = unreal.FRRooftopPropType
ROLE = unreal.FRRooftopRole
CONCEPT = unreal.FRBuildingConcept

# ---- District 1 layout -------------------------------------------------------------------------
# (label, x0, y0, size_x, size_y, roof_z, parapets{side:(height,thickness)}, role, respawn_ratio(x,y))
D1_BUILDINGS = [
    ('D1_Start',  0,     -1000, 2000, 2000, 2000, {'neg_x': (100, 20), 'pos_y': (100, 20), 'neg_y': (100, 20)}, ROLE.START, (0.3, 0.5)),
    # Row A: attached brownstones, divider walls between roofs, one 100cm step up (mantle).
    # Row houses get 90~120cm side parapets (y faces); faces the route crosses stay open (B3 south = safe-branch jump).
    ('D1_A1',     2000,  -800,  800,  1600, 2000, {'pos_y': (110, 20), 'neg_y': (110, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_A2',     2800,  -800,  800,  1600, 2100, {'pos_y': (90, 20), 'neg_y': (90, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_A3',     3600,  -800,  800,  1600, 2000, {'pos_y': (120, 20), 'neg_y': (120, 20)}, ROLE.NORMAL, (0.3, 0.5)),
    # 4m alley gap -> Row B
    ('D1_B1',     4800,  -800,  1000, 1600, 1900, {'pos_y': (100, 20), 'neg_y': (100, 20)}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_B2',     5800,  -800,  1000, 1600, 2000, {'pos_y': (120, 20), 'neg_y': (120, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_B3',     6800,  -800,  800,  1600, 2000, {'pos_y': (110, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    # Safe branch (south): 3m gaps
    ('D1_S1',     6800,  -2900, 1800, 1800, 2000, {'neg_y': (100, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_S2',     8900,  -2900, 1600, 1800, 2000, {'neg_y': (100, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    # Hard branch (east): 6.5m sprint gap, then 5.5m gap with a 100cm step up
    ('D1_H1',     8250,  -500,  1000, 1000, 2000, {}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_H2',     9800,  -600,  800,  1200, 2100, {}, ROLE.NORMAL, (0.5, 0.5)),
    # Merge roof 1
    ('D1_M1',     10900, -2900, 2400, 4000, 2000, {'pos_y': (100, 20), 'neg_y': (100, 20)}, ROLE.NORMAL, (0.2, 0.7)),
    # Row C: 4m gap, slide duct, 200cm step (sample climb), 5m gap
    ('D1_C1',     13700, -800,  1500, 1600, 2100, {'pos_y': (90, 20), 'neg_y': (90, 20)}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C2',     15200, -800,  1400, 1600, 2000, {'pos_y': (120, 20), 'neg_y': (120, 20)}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C3',     16600, -800,  1400, 1600, 2200, {'pos_y': (100, 20), 'neg_y': (100, 20)}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C4',     18500, -800,  1500, 1600, 2100, {'pos_y': (110, 20), 'neg_y': (110, 20)}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C5',     20000, -800,  1500, 1600, 2000, {'pos_y': (90, 20), 'neg_y': (90, 20)}, ROLE.NORMAL, (0.3, 0.5)),
    # Merge roof 2 = end of district 1
    ('D1_M2',     21900, -1500, 3000, 3000, 2100, {'pos_y': (100, 20), 'neg_y': (100, 20)}, ROLE.NORMAL, (0.2, 0.5)),
]

# (label, type, x, y, roof_z, yaw, size_override(x,y,z) or None)
D1_PROPS = [
    # Start roof: warm-up hurdle, chimney cluster, AC
    ('D1P_StartBench',   T.ROOF_BENCH,   1300, -400, 2000, 90, None),
    ('D1P_StartChim1',   T.CHIMNEY,      500,  500,  2000, 0,  None),
    ('D1P_StartChim2',   T.CHIMNEY,      620,  500,  2000, 0,  None),
    ('D1P_StartAC',      T.AC_UNIT,      700,  -800, 2000, 0,  None),
    # Row A: brownstone divider walls (hurdle) and chimneys
    ('D1P_A1Divider',    T.LOW_WALL,     2000, -800, 2000, 90, (1600, 0, 0)),
    ('D1P_A1Chim',       T.CHIMNEY,      2200, 500,  2000, 0,  None),
    ('D1P_A1Bench',      T.ROOF_BENCH,   2450, -700, 2000, 0,  None),
    ('D1P_A2Bench',      T.ROOF_BENCH,   3250, -500, 2100, 90, (1000, 0, 0)),
    ('D1P_A3Duct',       T.DUCT,         4250, -800, 2000, 90, (1600, 0, 0)),
    # Row B: AC cluster (mantle or weave), water tank (slide between legs), chimney
    ('D1P_B1AC1',        T.AC_UNIT,      5200, -600, 1900, 0,  None),
    ('D1P_B1AC2',        T.AC_UNIT,      5200, 250,  1900, 0,  None),
    ('D1P_B2Tank',       T.WATER_TANK,   6200, -150, 2000, 0,  None),
    ('D1P_B2Chim',       T.CHIMNEY,      6000, 600,  2000, 0,  None),
    ('D1P_B3Divider',    T.LOW_WALL,     6800, -800, 2000, 90, (1600, 0, 0)),
    # Safe branch: benches and piles
    ('D1P_S1Pile',       T.MATERIAL_PILE, 7500, -2300, 2000, 0, None),
    ('D1P_S1PlanterBox', T.PLANTER_BOX,  8150, -2200, 2000, 90, (600, 0, 0)),
    ('D1P_S2Bench',      T.ROOF_BENCH,   9600, -2000, 2000, 90, (800, 0, 0)),
    # Merge roof 1: stairhouse (optional climb), AC
    ('D1P_M1Stair',      T.STAIRHOUSE,   12000, 200, 2000, 0,  None),
    ('D1P_M1AC',         T.AC_UNIT,      11600, -2200, 2000, 0, None),
    # Row C
    ('D1P_C1Chim',       T.CHIMNEY,      14200, 500,  2100, 0,  None),
    ('D1P_C2Duct',       T.DUCT,         15950, -800, 2000, 90, (1600, 0, 0)),
    ('D1P_C3Bench',      T.ROOF_BENCH,   17300, -300, 2200, 90, (800, 0, 0)),
    ('D1P_C4AC',         T.AC_UNIT,      19000, -600, 2100, 0,  None),
    ('D1P_C4ACDeck',     T.AC_UNIT,      19300, -300, 2100, 0,  (200, 600, 0)),   # AC platform across the lane (mantle)
    # C1 chimney gates: two pairs flank the lane (300cm opening) so the run threads between stacks
    ('D1P_C1GateA1',     T.CHIMNEY,      14300, -230, 2100, 0,  None),
    ('D1P_C1GateA2',     T.CHIMNEY,      14300, 150,  2100, 0,  None),
    ('D1P_C1GateB1',     T.CHIMNEY,      14700, -230, 2100, 0,  None),
    ('D1P_C1GateB2',     T.CHIMNEY,      14700, 150,  2100, 0,  None),
    ('D1P_C5Bench',      T.ROOF_BENCH,   20700, -400, 2000, 90, (800, 0, 0)),
    ('D1P_M2Machine',    T.MACHINE_ROOM, 23500, -500, 2100, 0,  None),
]

# Decor layer: fills each roof outside the route lanes (hard lane y -300..300, safe lane y about -1900 on S1/S2,
# M1 diagonal from (11000,-1900) to (13300,0)). Same tuple format as D1_PROPS.
D1_DECOR = [
    # Start roof: two brownstones joined - chimney cluster, garden corner, clothesline, skylight, hatch
    ('D1D_StartChim3',   T.CHIMNEY,       560,  620,  2000, 0, None),
    ('D1D_StartBench2',  T.ROOF_BENCH,    1400, 600,  2000, 0, None),
    ('D1D_StartPlant1',  T.PLANTER,       1300, 800,  2000, 0, None),
    ('D1D_StartPlant2',  T.PLANTER,       1650, 800,  2000, 0, None),
    ('D1D_StartPlant3',  T.PLANTER,       1720, 700,  2000, 0, None),
    ('D1D_StartLine',    T.CLOTHESLINE_POSTS, 200, -700, 2000, 0, None),
    ('D1D_StartSky',     T.SKYLIGHT,      1000, 450,  2000, 0, None),
    ('D1D_StartHatch',   T.ROOF_HATCH,    300,  700,  2000, 0, None),
    # Row A
    ('D1D_A1Plant',      T.PLANTER,       2600, 550,  2000, 0, None),
    ('D1D_A1Vent',       T.VENT_PIPE,     2300, -600, 2000, 0, None),
    ('D1D_A1Sky',        T.SKYLIGHT,      2500, 400,  2000, 0, None),
    ('D1D_A2Chim1',      T.CHIMNEY,       2950, 550,  2100, 0, None),
    ('D1D_A2Chim2',      T.CHIMNEY,       3050, 550,  2100, 0, None),
    ('D1D_A2Sky',        T.SKYLIGHT,      3350, -700, 2100, 0, None),
    ('D1D_A2Vent',       T.VENT_PIPE,     3500, 600,  2100, 0, None),
    ('D1D_A3Plant',      T.PLANTER,       3700, -700, 2000, 0, None),
    ('D1D_A3Hatch',      T.ROOF_HATCH,    3800, 550,  2000, 0, None),
    ('D1D_A3Vent',       T.VENT_PIPE,     4350, -700, 2000, 0, None),
    # Row B
    ('D1D_B1PlantBox',   T.PLANTER_BOX,   5000, 500,  1900, 0, None),
    ('D1D_B1Plant1',     T.PLANTER,       5500, 550,  1900, 0, None),
    ('D1D_B1Plant2',     T.PLANTER,       5600, 650,  1900, 0, None),
    ('D1D_B1Sky',        T.SKYLIGHT,      5450, -650, 1900, 0, None),
    ('D1D_B2Chim2',      T.CHIMNEY,       6100, 600,  2000, 0, None),
    ('D1D_B2Hatch',      T.ROOF_HATCH,    6600, 500,  2000, 0, None),
    ('D1D_B2Vent',       T.VENT_PIPE,     5900, -700, 2000, 0, None),
    ('D1D_B3Line',       T.CLOTHESLINE_POSTS, 7050, 550, 2000, 0, None),   # marks the branch roof
    ('D1D_B3Vent',       T.VENT_PIPE,     6900, 650,  2000, 0, None),
    # Safe branch: rooftop gardens
    ('D1D_S1Plant1',     T.PLANTER,       7000, -2700, 2000, 0, None),
    ('D1D_S1Plant2',     T.PLANTER,       7100, -2700, 2000, 0, None),
    ('D1D_S1Plant3',     T.PLANTER,       7200, -2700, 2000, 0, None),
    ('D1D_S1Plant4',     T.PLANTER,       7000, -2600, 2000, 0, None),
    ('D1D_S1Bench',      T.ROOF_BENCH,    8200, -2700, 2000, 0, None),
    ('D1D_S1Line',       T.CLOTHESLINE_POSTS, 7600, -1300, 2000, 0, None),
    ('D1D_S1Sky',        T.SKYLIGHT,      8200, -1400, 2000, 0, None),
    ('D1D_S2Plant1',     T.PLANTER,       9100, -2700, 2000, 0, None),
    ('D1D_S2Plant2',     T.PLANTER,       9200, -2700, 2000, 0, None),
    ('D1D_S2Plant3',     T.PLANTER,       10300, -2700, 2000, 0, None),
    ('D1D_S2Line',       T.CLOTHESLINE_POSTS, 9800, -2700, 2000, 0, None),
    ('D1D_S2Hatch',      T.ROOF_HATCH,    9100, -1400, 2000, 0, None),
    ('D1D_S2Bench',      T.ROOF_BENCH,    9900, -1350, 2000, 0, None),
    # Hard branch: bare and narrow, one chimney each
    ('D1D_H1Chim',       T.CHIMNEY,       8400, 380,  2000, 0, None),
    ('D1D_H2Chim',       T.CHIMNEY,       10450, 450, 2100, 0, None),
    # Merge roof 1: pre-war apartment preview (second water tank, elevator machine room, AC row)
    ('D1D_M1Tank',       T.WATER_TANK,    12700, -2300, 2000, 0, None),
    ('D1D_M1Machine',    T.MACHINE_ROOM,  11200, 600,  2000, 0, None),
    ('D1D_M1Hatch',      T.ROOF_HATCH,    12600, 700,  2000, 0, None),
    ('D1D_M1AC2',        T.AC_UNIT,       11900, -2700, 2000, 0, None),
    ('D1D_M1AC3',        T.AC_UNIT,       12200, -2700, 2000, 0, None),
    ('D1D_M1Fan',        T.EXHAUST_FAN,   13000, -1300, 2000, 0, None),
    # Row C: every house a little different
    ('D1D_C1Sky',        T.SKYLIGHT,      14900, -650, 2100, 0, None),
    ('D1D_C1Plant',      T.PLANTER,       13900, 600,  2100, 0, None),
    ('D1D_C2Line',       T.CLOTHESLINE_POSTS, 16100, 550, 2000, 0, None),
    ('D1D_C2Vent',       T.VENT_PIPE,     15400, -650, 2000, 0, None),
    ('D1D_C2Plant',      T.PLANTER,       16400, -650, 2000, 0, None),
    ('D1D_C3Chim1',      T.CHIMNEY,       16800, 500,  2200, 0, None),
    ('D1D_C3Chim2',      T.CHIMNEY,       16900, 500,  2200, 0, None),
    ('D1D_C3Sky',        T.SKYLIGHT,      17600, -650, 2200, 0, None),
    ('D1D_C3Hatch',      T.ROOF_HATCH,    17700, 500,  2200, 0, None),
    ('D1D_C4Plant1',     T.PLANTER,       18700, 600,  2100, 0, None),
    ('D1D_C4Plant2',     T.PLANTER,       18800, 600,  2100, 0, None),
    ('D1D_C4Vent',       T.VENT_PIPE,     19800, -650, 2100, 0, None),
    ('D1D_C5Line',       T.CLOTHESLINE_POSTS, 20200, 550, 2000, 0, None),
    ('D1D_C5Sky',        T.SKYLIGHT,      21000, -650, 2000, 0, None),
    ('D1D_C5Plant',      T.PLANTER,       21300, 600,  2000, 0, None),
    ('D1D_C5Chim',       T.CHIMNEY,       20300, -650, 2000, 0, None),
    # Merge roof 2: office preview (AC row, exhaust fans, duct run)
    ('D1D_M2AC1',        T.AC_UNIT,       22600, 700,  2100, 0, None),
    ('D1D_M2AC2',        T.AC_UNIT,       22900, 700,  2100, 0, None),
    ('D1D_M2AC3',        T.AC_UNIT,       23200, 700,  2100, 0, None),
    ('D1D_M2Fan1',       T.EXHAUST_FAN,   24300, 600,  2100, 0, None),
    ('D1D_M2Fan2',       T.EXHAUST_FAN,   24300, 900,  2100, 0, None),
    ('D1D_M2Fan3',       T.EXHAUST_FAN,   22400, -1000, 2100, 0, None),
    ('D1D_M2Duct',       T.DUCT,          22300, -1300, 2100, 0, None),
]

D1_BONUS = [('D1_BonusH1', 8750, 0, 2000 + 120), ('D1_BonusH2', 10200, 0, 2100 + 120)]
D1_DEBUG_TP = [(1, 'D1 START', 600, 0, 2000), (2, 'D1 BRANCH', 7200, 0, 2000), (3, 'D1 MERGE1', 11400, -1000, 2000), (4, 'D1 END', 22500, 0, 2100)]

# Goal placeholder (unreachable for now): tall tower straight ahead from the start roof.
GOAL_TOWER = ('Goal_TowerPlaceholder', 45000, -1500, 3000, 3000, 9000)


def _spawn(cls, loc, rot=(0, 0, 0)):
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    return sub.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(*rot))


def _rebuild(actor, loc):
    # Moving the actor reruns its construction script so kit actors reassemble with the new values.
    actor.set_actor_location(unreal.Vector(loc[0], loc[1], loc[2] + 1), False, False)
    actor.set_actor_location(unreal.Vector(*loc), False, False)


def building(label, x0, y0, sx, sy, roof, parapets, role, ratio, folder, concept=CONCEPT.BROWNSTONE, zone=True):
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


def prop(label, ptype, x, y, z, yaw, size, folder):
    a = _spawn(unreal.FRRooftopProp, (x, y, z), (0, 0, yaw))
    a.set_actor_label(label); a.set_folder_path(folder)
    a.set_editor_property('prop_type', ptype)
    if size:
        a.set_editor_property('size_override', unreal.Vector(*[float(v) for v in size]))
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
    building(g[0], g[1], g[2], g[3], g[4], g[5], {'pos_x': (120, 20), 'neg_x': (120, 20), 'pos_y': (120, 20), 'neg_y': (120, 20)}, ROLE.GOAL, (0.5, 0.5), 'Course01/Base', CONCEPT.TOWER)


def build_district1():
    clear_folder('Course01/D1')
    for b in D1_BUILDINGS:
        building(*b, folder='Course01/D1/Buildings')
    for p in D1_PROPS:
        prop(*p, folder='Course01/D1/Props')
    for p in D1_DECOR:
        prop(*p, folder='Course01/D1/Decor')
    for label, x, y, z in D1_BONUS:
        a = _spawn(unreal.FRTimeBonusPickup, (x, y, z)); a.set_actor_label(label); a.set_folder_path('Course01/D1/Bonus')
    for slot, text, x, y, z in D1_DEBUG_TP:
        a = _spawn(unreal.FRDebugTeleportPoint, (x, y, z)); a.set_actor_label('DebugTP_%d' % slot); a.set_folder_path('Course01/D1/DebugTeleport')
        a.set_editor_property('slot_index', slot); a.set_editor_property('label', text)
