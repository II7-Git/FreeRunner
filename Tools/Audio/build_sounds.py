# -*- coding: utf-8 -*-
"""효과음 데이터 (2026-12-05).

/Game/FreeRunner/Data/DA_Sounds (UFRSoundSet)와 엘리베이터 거리 감쇠 ATT_FR_Elevator를 만든다.
소리를 바꿀 때는 에디터에서 DA를 직접 고치지 말고 아래 SOUNDS 표를 고친 뒤 build_all()을 다시 돌린다.

소리 출처 (Content/FreeRunner 밖, Git 미추적 — 다른 PC는 에디터 Fab 탭에서 설치):
  - Hove Audio "Whoosh Sound Effects Pack Lite Edition" -> /Game/WhooshSFXPackLite (이동 휙 소리)
  - Cyrex Studios "Free UI Soundpack" -> /Game/Free_UI (주행 알림, 메뉴 버튼, 엘리베이터 버튼·도착)
  - 엘리베이터 모터는 맞는 소리가 없어 샘플 바람 소리를 낮은 피치로 쓴다 (임시).

실행 (MCP execute_python):
  exec(open('D:/UnrealProject/FreeRunner/Tools/Audio/build_sounds.py', encoding='utf-8').read(), globals())
  build_all()
"""
import unreal

DATA_DIR = '/Game/FreeRunner/Data'
AUDIO_DIR = '/Game/FreeRunner/Audio'
SOUND_SET = DATA_DIR + '/DA_Sounds'
ELEVATOR_ATT = AUDIO_DIR + '/ATT_FR_Elevator'

W = '/Game/WhooshSFXPackLite/Cues/Whooshes_SFX_Pack_Lite/'
U = '/Game/Free_UI/CUE/'

# 속성 이름 -> (소리 경로, 볼륨, 피치, 피치 흔들림)
SOUNDS = {
    # 이동 (캐릭터 2D, 일시정지하면 함께 멈춤)
    'wall_run_start': (W + 'Medium/Standard/MOVEActv_Medium_HA_WHOOSH_04_Cue', 0.6, 1.0, 0.05),
    'wall_climb_start': (W + 'Short/Standard/MOVEActv_Short_HA_WHOOSH_08_Cue', 0.5, 1.0, 0.05),
    'wall_climb_boost': (W + 'Short/Heavy/MOVEActv_ShortHeavy_HA_WHOOSH_01_Cue', 0.7, 1.0, 0.05),
    'jump': (W + 'Extra_Fast/Standard/MOVEActv_ExtraFast_HA_WHOOSH_01_Cue', 0.7, 1.0, 0.06),  # 일반 점프 = 벽 차고 점프와 같은 소리
    'wall_jump': (W + 'Extra_Fast/Standard/MOVEActv_ExtraFast_HA_WHOOSH_01_Cue', 0.7, 1.0, 0.06),
    'parapet_jump': (W + 'Medium/Heavy/MOVEActv_MediumHeavy_HA_WHOOSH_09_Cue', 0.8, 1.0, 0.0),
    # 주행 (HUD, UI 소리라 일시정지 중에도 들림)
    'run_start': (U + 'Modern4_Cue', 0.6, 1.0, 0.0),
    'bonus': (U + 'Retro1_Cue', 0.7, 1.0, 0.04),
    'fall': (U + 'Abstract1_Cue', 0.7, 0.8, 0.0),
    'finish': (U + 'Modern10_Cue', 0.8, 1.0, 0.0),
    'new_best': (U + 'Retro10_Cue', 0.8, 1.0, 0.0),
    # 엘리베이터 (3D, ATT_FR_Elevator)
    'elevator_button': (U + 'Modern2_Cue', 0.6, 1.0, 0.0),
    'elevator_motor_loop': ('/Game/Audio/Ambient/Starter_Wind06', 0.5, 0.45, 0.0),
    'elevator_arrive': (U + 'Coffee1_Cue', 0.7, 1.0, 0.0),
}

# 메뉴 버튼 소리는 Tools/UI/build_run_ui.py의 BUTTON_HOVER_SOUND·BUTTON_PRESS_SOUND (버튼 스타일에 들어감).

# 엘리베이터 소리 거리 감쇠 (cm): 안쪽 반경까지 최대, 그 뒤 FALLOFF만큼 줄어 0.
ELEVATOR_INNER_RADIUS = 300.0
ELEVATOR_FALLOFF = 2500.0

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def _load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError('소리를 찾지 못함: %s (Fab 팩 설치 확인)' % path)
    return asset


def _get_or_create(path, cls, factory):
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    folder, name = path.rsplit('/', 1)
    return tools.create_asset(name, folder, cls, factory)


def build_attenuation():
    att = _get_or_create(ELEVATOR_ATT, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    s = att.get_editor_property('attenuation')
    s.set_editor_property('attenuate', True)
    s.set_editor_property('spatialize', True)
    s.set_editor_property('attenuation_shape', unreal.AttenuationShape.SPHERE)
    s.set_editor_property('attenuation_shape_extents', unreal.Vector(ELEVATOR_INNER_RADIUS, 0, 0))
    s.set_editor_property('falloff_distance', ELEVATOR_FALLOFF)
    att.set_editor_property('attenuation', s)
    eal.save_asset(ELEVATOR_ATT, False)
    return att


def build_sound_set():
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.FRSoundSet)
    ds = _get_or_create(SOUND_SET, unreal.FRSoundSet, factory)
    if not isinstance(ds, unreal.FRSoundSet):
        raise RuntimeError('DA_Sounds가 FRSoundSet이 아님')
    for prop, (path, vol, pitch, jitter) in SOUNDS.items():
        cue = unreal.FRSoundCue()
        cue.set_editor_property('sound', _load(path))
        cue.set_editor_property('volume', vol)
        cue.set_editor_property('pitch', pitch)
        cue.set_editor_property('pitch_jitter', jitter)
        ds.set_editor_property(prop, cue)
    ds.set_editor_property('elevator_attenuation', eal.load_asset(ELEVATOR_ATT))
    eal.save_asset(SOUND_SET, False)
    return ds


def build_all():
    build_attenuation()
    ds = build_sound_set()
    return {k: str(ds.get_editor_property(k).get_editor_property('sound').get_name()) for k in SOUNDS}
