# -*- coding: utf-8 -*-
"""게임 시작·엔딩 연출 설정 (2026-12-07).

/Game/FreeRunner/Data/DA_Presentation (UFRPresentationSettings)을 만든다.
값을 바꿀 때는 에디터에서 DA를 직접 고치지 말고 아래 PRESENTATION 표를 고친 뒤 build_all()을 다시 돌린다.
거리 cm, 시간 초, 각도 도. 각 값의 뜻은 Source/FreeRunner/Core/FRPresentationSettings.h 주석 참고.

실행 (MCP execute_python):
  exec(open('D:/UnrealProject/FreeRunner/Tools/Presentation/build_presentation.py', encoding='utf-8').read(), globals())
  build_all()
"""
import unreal

SETTINGS = '/Game/FreeRunner/Data/DA_Presentation'

# 팔 풀기 몽타주 (상체 슬롯 UpperBody). 아직 없음 — 동작을 넣으면 경로를 적는다.
STRETCH_MONTAGE = None

PRESENTATION = {
    # 공통
    'walk_accept_radius': 25.0,
    'walk_timeout_margin': 1.5,
    'walk_speed': 200.0,
    # 시작
    'intro_flight_time': 3.0,
    'intro_flight_max_lift': 4000.0,
    'intro_walk_lead_time': 0.3,
    'intro_camera_offset': (-700.0, 220.0, 190.0),
    'intro_look_offset': (400.0, 0.0, 90.0),
    'intro_camera_fov': 75.0,
    'intro_walk_in_distance': 1000.0,
    'intro_walk_in_side': 'LEFT',  # 캐릭터가 시작 숏 화면 왼쪽에서 걸어 들어오는 자리 우선 (ANY / LEFT / RIGHT, 2026-12-08)
    'intro_stretch_delay': 0.6,
    'intro_handoff_blend_time': 1.0,
    # 엔딩
    'beacon_fade_time': 0.6,
    'outro_front_time': 2.5,
    'outro_front_distance': 320.0,
    'outro_front_height': 40.0,
    'outro_front_fov': 60.0,
    'outro_look_height': 50.0,
    'outro_face_course_turn_rate': 240.0,  # 기둥 가운데에서 출발 지점 쪽으로 돌아서는 속도 (도/초, 2026-12-08)
    'outro_front_hold': 0.8,
    'outro_pull_back_time': 8.0,
    'outro_min_pull_back_turn': 90.0,
    'outro_final_distance': 5500.0,
    'outro_final_height': 2200.0,
    'outro_final_fov': 70.0,
    'outro_far_look_distance': 20000.0,
    'outro_far_look_drop': 4000.0,
    'outro_drift_yaw_speed': 1.5,
}

eal = unreal.EditorAssetLibrary


def build_all():
    if eal.does_asset_exist(SETTINGS):
        ds = eal.load_asset(SETTINGS)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.FRPresentationSettings)
        folder, name = SETTINGS.rsplit('/', 1)
        ds = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.FRPresentationSettings, factory)
    if not isinstance(ds, unreal.FRPresentationSettings):
        raise RuntimeError('DA_Presentation이 FRPresentationSettings가 아님')
    for prop, value in PRESENTATION.items():
        if isinstance(value, tuple):
            value = unreal.Vector(*value)
        elif prop == 'intro_walk_in_side':
            value = getattr(unreal.FRScreenSide, value)
        ds.set_editor_property(prop, value)
    montage = eal.load_asset(STRETCH_MONTAGE) if STRETCH_MONTAGE else None
    ds.set_editor_property('intro_stretch_montage', montage)
    if not eal.save_asset(SETTINGS, False):
        raise RuntimeError('저장 실패: ' + SETTINGS)
    return {k: str(ds.get_editor_property(k)) for k in PRESENTATION}
