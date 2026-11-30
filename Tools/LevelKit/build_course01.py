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
    # Row A: attached brownstones, divider walls between roofs, one 100cm step up (mantle)
    ('D1_A1',     2000,  -800,  800,  1600, 2000, {}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_A2',     2800,  -800,  800,  1600, 2100, {}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_A3',     3600,  -800,  800,  1600, 2000, {}, ROLE.NORMAL, (0.3, 0.5)),
    # 4m alley gap -> Row B
    ('D1_B1',     4800,  -800,  1000, 1600, 1900, {}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_B2',     5800,  -800,  1000, 1600, 2000, {}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_B3',     6800,  -800,  800,  1600, 2000, {}, ROLE.NORMAL, (0.5, 0.5)),
    # Safe branch (south): 3m gaps
    ('D1_S1',     6800,  -2900, 1800, 1800, 2000, {'neg_y': (100, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_S2',     8900,  -2900, 1600, 1800, 2000, {'neg_y': (100, 20)}, ROLE.NORMAL, (0.5, 0.5)),
    # Hard branch (east): 6.5m sprint gap, then 5.5m gap with a 100cm step up
    ('D1_H1',     8250,  -500,  1000, 1000, 2000, {}, ROLE.NORMAL, (0.5, 0.5)),
    ('D1_H2',     9800,  -600,  800,  1200, 2100, {}, ROLE.NORMAL, (0.5, 0.5)),
    # Merge roof 1
    ('D1_M1',     10900, -2900, 2400, 4000, 2000, {'pos_y': (100, 20), 'neg_y': (100, 20)}, ROLE.NORMAL, (0.2, 0.7)),
    # Row C: 4m gap, slide duct, 200cm step (sample climb), 5m gap
    ('D1_C1',     13700, -800,  1500, 1600, 2100, {}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C2',     15200, -800,  1400, 1600, 2000, {}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C3',     16600, -800,  1400, 1600, 2200, {}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C4',     18500, -800,  1500, 1600, 2100, {}, ROLE.NORMAL, (0.3, 0.5)),
    ('D1_C5',     20000, -800,  1500, 1600, 2000, {}, ROLE.NORMAL, (0.3, 0.5)),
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
    ('D1P_S2Bench',      T.ROOF_BENCH,   9600, -2000, 2000, 90, (800, 0, 0)),
    # Merge roof 1: stairhouse (optional climb), AC
    ('D1P_M1Stair',      T.STAIRHOUSE,   12000, 200, 2000, 0,  None),
    ('D1P_M1AC',         T.AC_UNIT,      11600, -2200, 2000, 0, None),
    # Row C
    ('D1P_C1Chim',       T.CHIMNEY,      14200, 500,  2100, 0,  None),
    ('D1P_C2Duct',       T.DUCT,         15950, -800, 2000, 90, (1600, 0, 0)),
    ('D1P_C3Bench',      T.ROOF_BENCH,   17300, -300, 2200, 90, (800, 0, 0)),
    ('D1P_C4AC',         T.AC_UNIT,      19000, -600, 2100, 0,  None),
    ('D1P_C5Bench',      T.ROOF_BENCH,   20700, -400, 2000, 90, (800, 0, 0)),
    ('D1P_M2Machine',    T.MACHINE_ROOM, 23500, -500, 2100, 0,  None),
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
    for label, x, y, z in D1_BONUS:
        a = _spawn(unreal.FRTimeBonusPickup, (x, y, z)); a.set_actor_label(label); a.set_folder_path('Course01/D1/Bonus')
    for slot, text, x, y, z in D1_DEBUG_TP:
        a = _spawn(unreal.FRDebugTeleportPoint, (x, y, z)); a.set_actor_label('DebugTP_%d' % slot); a.set_folder_path('Course01/D1/DebugTeleport')
        a.set_editor_property('slot_index', slot); a.set_editor_property('label', text)
