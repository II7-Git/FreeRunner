# -*- coding: utf-8 -*-
"""PIE check for the parkour FX systems (2026-12-08).

Niagara Set Parameters modules sometimes keep the old bytecode after a scripted build: the particles spawn at the
emitter origin with the template size and colour, so the effect is invisible. The editor's compile state still says
everything is up to date, so the only reliable check is the simulation itself.

Run during PIE (through the editor MCP Python tool):
    exec(open('D:/UnrealProject/FreeRunner/Tools/FX/check_fx.py', encoding='utf-8').read())
    await check()                 # all systems from build_fx.SYSTEMS, 30 m above the player
    await check(['NS_FR_Jump'])

Each system is spawned on its own, one frame of particle data is dumped to the log (fx.DumpParticleData) and the
rows are matched to emitters by Lifetime (unique per emitter inside one system). An emitter is BAD when every
particle sits at the exact origin with a template-sized sprite. Fix with build_fx.repair({system: [emitter, ...]})
after stopping PIE.
"""
import asyncio
import re

import unreal

LOG = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_log_dir()) + 'FreeRunner.log'
_fx = {}
exec(open('D:/UnrealProject/FreeRunner/Tools/FX/build_fx.py', encoding='utf-8-sig').read(), _fx)
FXSYS = _fx['SYSTEMS']
TEMPLATE_SPRITE_MAX = 12.0   # the template emitter's sprites are 3..7 cm
DUMP_DELAY = 0.06            # seconds after spawning, so every burst has spawned


def _game_world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()


def _nlines():
    with open(LOG, encoding='utf-8', errors='ignore') as f:
        return sum(1 for _ in f)


def _groups(start):
    """Particle rows written since line `start`, grouped by Lifetime: lifetime -> [rows, rows that look broken]."""
    out = {}
    with open(LOG, encoding='utf-8', errors='ignore') as f:
        lines = f.read().splitlines()[start:]
    for ln in lines:
        if '| Age(' not in ln:
            continue
        life = float(re.search(r'\| Lifetime\(([-\d.e]+)', ln).group(1))
        pos = re.search(r'\| Position\(X: ([-\d.e]+) Y: ([-\d.e]+) Z: ([-\d.e]+) \)', ln)
        size = re.search(r'\| SpriteSize\(X: ([-\d.e]+)', ln)
        g = out.setdefault(round(life, 3), [0, 0])
        g[0] += 1
        if pos and all(abs(float(v)) < 1e-3 for v in pos.groups()) and (
                size is None or float(size.group(1)) < TEMPLATE_SPRITE_MAX):
            g[1] += 1
    return out


async def check_one(name, origin):
    world = _game_world()
    start = _nlines()
    unreal.NiagaraFunctionLibrary.spawn_system_at_location(
        world, unreal.load_asset('/Game/FreeRunner/FX/' + name), origin, unreal.Rotator(0, 0, 0))
    await asyncio.sleep(DUMP_DELAY)
    unreal.SystemLibrary.execute_console_command(world, 'fx.DumpParticleData 1')
    await asyncio.sleep(0.03)
    unreal.SystemLibrary.execute_console_command(world, 'fx.DumpParticleData 0')
    await asyncio.sleep(0.25)
    groups = _groups(start)
    res = {}
    for spec in FXSYS[name]['emitters']:
        g = groups.get(round(spec['life'], 3))
        if g is None:
            res[spec['name']] = 'missing'   # nothing spawned yet (looping emitters) or the lifetime is not unique
        elif g[1] == g[0]:
            res[spec['name']] = 'BAD'
        else:
            res[spec['name']] = 'ok'
    return res


async def check(names=None, origin=None):
    """Returns {system: {emitter: 'ok' | 'BAD' | 'missing'}}."""
    if origin is None:
        pawn = unreal.GameplayStatics.get_player_pawn(_game_world(), 0)
        origin = pawn.get_actor_location() + unreal.Vector(0, 0, 3000)
    return {n: await check_one(n, origin) for n in names or FXSYS}
