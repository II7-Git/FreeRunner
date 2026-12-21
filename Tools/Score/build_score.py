# -*- coding: utf-8 -*-
"""점수 규칙 (2026-12-21, 기획서 5장).

/Game/FreeRunner/Data/DA_Score (UFRScoreSet)을 만든다.
값을 바꿀 때는 에디터에서 DA를 직접 고치지 말고 아래 표를 고친 뒤 build_all()을 다시 돌린다.
최종 점수 = 시간 점수 + 파쿠르 점수
  시간 점수 = (PAR_TIME - 기록 시간) x TIME_POINTS_PER_SECOND, 기준보다 느리면 0
  파쿠르 점수 = 동작 점수 x 콤보 배율 (한 판에 같은 장애물·같은 동작은 한 번만)
기준 시간을 바꾸면 다음 게임 시작 때 저장된 기록의 시간 점수도 다시 계산된다 (UFRRecordSubsystem::ApplyScoreRules).

실행 (MCP execute_python):
  exec(open('D:/UnrealProject/FreeRunner/Tools/Score/build_score.py', encoding='utf-8').read(), globals())
  build_all()
"""
import unreal

SETTINGS = '/Game/FreeRunner/Data/DA_Score'

# 동작별 기본 점수 (EFRParkourAction 이름)
ACTION_POINTS = {
    'HURDLE': 100,
    'VAULT': 150,
    'MANTLE': 100,
    'LEDGE_GRAB': 150,    # 벽 오르기 끝·2m 오르기에서 가장자리 잡기
    'CLIMB_BOOST': 100,
    'WALL_RUN': 150,
    'WALL_JUMP': 200,
    'SLIDE': 50,          # 머리 위에 장애물이 있을 때만
    'PARAPET_JUMP': 250,
}

# 한 판 약 3분 30초 ~ 4분 30초 (기획서 3-1). 240초면 시간 점수 7,200 — 파쿠르 점수와 비슷한 크기가 되게 잡았다.
PAR_TIME = 480.0
TIME_POINTS_PER_SECOND = 30.0

COMBO = {
    'combo_window': 2.0,
    'combo_step': 0.1,
    'combo_max_multiplier': 2.0,
}

eal = unreal.EditorAssetLibrary


def build_all():
    if eal.does_asset_exist(SETTINGS):
        ds = eal.load_asset(SETTINGS)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.FRScoreSet)
        folder, name = SETTINGS.rsplit('/', 1)
        ds = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.FRScoreSet, factory)
    if not isinstance(ds, unreal.FRScoreSet):
        raise RuntimeError('DA_Score가 FRScoreSet이 아님')
    points = unreal.Map(unreal.FRParkourAction, int)
    for action, value in ACTION_POINTS.items():
        points[getattr(unreal.FRParkourAction, action)] = value
    ds.set_editor_property('action_points', points)
    ds.set_editor_property('par_time', PAR_TIME)
    ds.set_editor_property('time_points_per_second', TIME_POINTS_PER_SECOND)
    for prop, value in COMBO.items():
        ds.set_editor_property(prop, value)
    if not eal.save_asset(SETTINGS, False):
        raise RuntimeError('저장 실패: ' + SETTINGS)
    return {str(k): v for k, v in ds.get_editor_property('action_points').items()}
