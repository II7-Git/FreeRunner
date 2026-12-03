# -*- coding: utf-8 -*-
"""리스폰 위치 점검 (2026-12-03, 옥상 오브젝트에 끼어 리스폰되던 문제).

에디터 월드:
    exec(open(r'D:/UnrealProject/FreeRunner/Tools/LevelKit/check_respawn.py', encoding='utf-8').read(), globals())
    blocked_respawn_points()   -> 리스폰 화살표 자리에 캐릭터를 막는 오브젝트가 있는 옥상 목록
PIE (async):
    await respawn_test(['H_c0r1N_4', ...])  -> 그 옥상에 내려선 뒤 떨어뜨려, 리스폰된 자리가 비어 있는지
"""
import asyncio
import unreal

CAPSULE_R = 35.0
CAPSULE_HH = 92.0
OBJ = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2]


def _label(actor):
    parent = actor.get_attach_parent_actor()
    return parent.get_actor_label() if parent else actor.get_actor_label()


def _blockers(world, center, ignore, shrink=0.0):
    comps = unreal.SystemLibrary.capsule_overlap_components(
        world, center, CAPSULE_R - shrink, CAPSULE_HH - shrink, OBJ, None, ignore) or []
    out = []
    for cp in comps:
        if cp.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION:
            continue
        if cp.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN) != unreal.CollisionResponseType.ECR_BLOCK:
            continue
        out.append(_label(cp.get_owner()))
    return out


def _zones(world):
    return unreal.GameplayStatics.get_all_actors_of_class(world, unreal.FRRooftopZone)


def blocked_respawn_points(world=None):
    world = world or unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    bad = []
    for z in _zones(world):
        loc = z.get_editor_property('respawn_point').get_world_location()
        hits = _blockers(world, unreal.Vector(loc.x, loc.y, loc.z + CAPSULE_HH + 2), [z])
        if hits:
            bad.append((_label(z), [round(loc.x), round(loc.y), round(loc.z)], hits[:3]))
    return bad


def _pie_world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()


def _runner(world):
    chars = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.FRRunnerCharacter)
    return chars[0] if chars else None


async def _wait_grounded(ch, timeout=4.0):
    t = 0.0
    while t < timeout:
        await asyncio.sleep(0.1)
        t += 0.1
        if ch.character_movement.movement_mode == unreal.MovementMode.MOVE_WALKING:
            return True
    return False


async def respawn_test(building_labels, fall_z=150.0):
    """옥상마다: 리스폰 화살표 위 4m에서 떨어뜨려 그 옥상(오브젝트 위라도)에 내려서게 해 체크포인트로 만든 뒤,
    거리 낙하 영역으로 옮겨 낙하 → 리스폰된 자리를 잰다."""
    world = _pie_world()
    ch = _runner(world)
    zones = {_label(z): z for z in _zones(world)}
    res = {}
    for name in building_labels:
        z = zones.get(name)
        if z is None:
            res[name] = 'zone 없음'
            continue
        p = z.get_editor_property('respawn_point').get_world_location()
        ch.character_movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        ch.set_actor_location(unreal.Vector(p.x, p.y, p.z + 400), False, True)
        landed = await _wait_grounded(ch)
        land = ch.get_actor_location()
        # 낙하 영역으로
        ch.set_actor_location(unreal.Vector(p.x + 3000, p.y, fall_z), False, True)
        await asyncio.sleep(0.3)
        start = ch.get_actor_location()
        t = 0.0
        while t < 8.0:
            await asyncio.sleep(0.2)
            t += 0.2
            cur = ch.get_actor_location()
            if cur.z > p.z - 100 and (cur - start).length() > 500:
                break
        await asyncio.sleep(0.5)
        cur = ch.get_actor_location()
        feet_z = cur.z - CAPSULE_HH
        # 바닥에 닿은 캡슐이 지붕과 겹쳐 잡히지 않게 조금 띄우고 줄여서 본다.
        hits = _blockers(world, unreal.Vector(cur.x, cur.y, cur.z + 8), [ch], shrink=4)
        res[name] = {
            'landed': landed, 'land_z': round(land.z),
            'respawn': [round(cur.x), round(cur.y), round(feet_z)],
            'moved_cm': round(((cur.x - p.x) ** 2 + (cur.y - p.y) ** 2) ** 0.5),
            'roof_dz': round(feet_z - p.z), 'blockers': hits,
        }
    return res
