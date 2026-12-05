# -*- coding: utf-8 -*-
"""ISM 재질 사용 표시 맞추기 (2026-12-05).

옥상 오브젝트 겉모습(Visual0~5)·충돌 상자(SolidPieces)·거리 꾸밈 PCG는 인스턴스 메시(ISM)로 그린다.
재질에 bUsedWithInstancedStaticMeshes가 꺼져 있으면 에디터는 화면에 처음 그릴 때 메모리에서만 켜고 저장하지 않는다.
PIE에서 처음 그려지거나 패키징하면 엔진 기본 재질(회색)로 나온다 — 실외기·합판 가벽 텍스처가 사라졌던 원인.

열린 레벨의 ISM 컴포넌트가 쓰는 모든 기본 재질에 표시를 켜고 저장한다.
Fab·샘플 팩 재질(Git 밖)도 고치므로, 다른 PC에서는 팩을 설치한 뒤 이 스크립트를 한 번 돌린다.
표시만 켜는 것이라 되돌리려면 재질에서 다시 끄면 된다.

실행 (MCP execute_python, 코스 맵을 연 상태):
  exec(open('D:/UnrealProject/FreeRunner/Tools/LevelKit/ensure_ism_usage.py', encoding='utf-8').read(), globals())
  ensure_ism_usage()
"""
import unreal


def missing_ism_usage(world=None):
    """열린 레벨의 ISM이 쓰는 기본 재질 중 표시가 꺼진 것 {경로: 재질}."""
    world = world or unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    found = {}
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for comp in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            if comp.get_instance_count() == 0:
                continue
            for mi in comp.get_materials():
                base = mi.get_base_material() if mi else None
                if base is None:
                    continue
                path = base.get_path_name().split('.')[0]
                if path not in found and not base.get_editor_property('used_with_instanced_static_meshes'):
                    found[path] = base
    return found


def ensure_ism_usage(world=None):
    """표시를 켜고 재컴파일·저장한다. 고친 재질 경로 목록을 돌려준다."""
    MEL = unreal.MaterialEditingLibrary
    EAL = unreal.EditorAssetLibrary
    fixed = []
    for path, mat in sorted(missing_ism_usage(world).items()):
        if path.startswith('/Engine/'):
            # 엔진 기본 재질(WorldGridMaterial 등)은 엔진 폴더라 저장하지 않는다.
            continue
        mat.set_editor_property('used_with_instanced_static_meshes', True)
        MEL.recompile_material(mat)
        if not EAL.save_asset(path, False):
            raise RuntimeError('저장 실패: ' + path)
        fixed.append(path)
    return fixed
