# -*- coding: utf-8 -*-
"""효과음·배경 음악 데이터 (2026-12-05, 음악 2026-12-08).

/Game/FreeRunner/Data/DA_Sounds (UFRSoundSet)와 엘리베이터 거리 감쇠 ATT_FR_Elevator를 만든다.
소리를 바꿀 때는 에디터에서 DA를 직접 고치지 말고 아래 SOUNDS 표를 고친 뒤 build_all()을 다시 돌린다.

소리 출처 (Content/FreeRunner 밖, Git 미추적 — 다른 PC는 에디터 Fab 탭에서 설치):
  - Hove Audio "Whoosh Sound Effects Pack Lite Edition" -> /Game/WhooshSFXPackLite (이동 휙 소리)
  - Cyrex Studios "Free UI Soundpack" -> /Game/Free_UI (주행 알림, 메뉴 버튼, 엘리베이터 버튼·도착)
  - MuzStation Game Music "Free Music Starter Pack for Games, Video & Streams" -> /Game/FreeMusicStarterPack (배경 음악,
    출처 표기 필요 없음)
  - 낙하 충격음은 GASP 샘플 폴리 (/Game/Audio/Foley)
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
    # 낙하: 떨어지는 순간 낮게 깔리는 휙 소리 + 거리에 부딪힐 때 몸 구르는 소리 (2026-12-08, 예전엔 UI 알림음 Abstract1)
    'fall': (W + 'Long/Heavy/MOVEActv_LongHeavy_HA_WHOOSH_07_Cue', 0.9, 0.7, 0.0),
    'fall_impact': ('/Game/Audio/Foley/SoundWaves/Body/Foley_bs_1p_body_concrete_tumble_03', 1.0, 0.9, 0.05),
    'finish': (U + 'Modern10_Cue', 0.8, 1.0, 0.0),
    'new_best': (U + 'Retro10_Cue', 0.8, 1.0, 0.0),
    # 엘리베이터 (3D, ATT_FR_Elevator)
    'elevator_button': (U + 'Modern2_Cue', 0.6, 1.0, 0.0),
    'elevator_motor_loop': ('/Game/Audio/Ambient/Starter_Wind06', 0.5, 0.45, 0.0),
    'elevator_arrive': (U + 'Coffee1_Cue', 0.7, 1.0, 0.0),
}

# 배경 음악 (UFRMusicSubsystem, 2026-12-08). 곡 이름·길이로 고른 것이라 들어 보고 바꾼다.
# 반복 표시가 없는 곡도 끝나면 다시 튼다. 효과음에 집중할 수 있게 MUSIC_SETTINGS['music_volume']로 작게 깐다.
M = '/Game/FreeMusicStarterPack/'
MUSIC = {
    'title_music': (M + 'FuturisticAmbient/Wavs/Futuristic_Ambient_-_Track__1', 1.0, 1.0, 0.0),
    'run_music': (M + 'ElectronicTechnoMusic/Wavs/Electronic_Techno_Theme_1__looped_', 1.0, 1.0, 0.0),
    'finish_music': (M + 'CyberpunkMusic/Wavs/Cyberpunk_Ambient_-_Theme__2', 1.0, 1.0, 0.0),
}

# 음악 조정값 (볼륨 배율 0~1, 시간은 실제 초, 주파수 Hz). 뜻은 Source/FreeRunner/Core/FRSoundSet.h 주석.
MUSIC_SETTINGS = {
    'music_volume': 0.25,
    'music_crossfade_time': 2.0,
    'music_mood_change_time': 0.3,
    'paused_music_volume': 0.5,
    'falling_music_volume': 0.15,
    'muffled_low_pass_frequency': 800.0,
    'sfx_duck_volume': 0.6,
    'sfx_duck_attack_time': 0.05,
    'sfx_duck_hold_time': 0.3,
    'sfx_duck_release_time': 0.5,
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
    for prop, (path, vol, pitch, jitter) in list(SOUNDS.items()) + list(MUSIC.items()):
        cue = unreal.FRSoundCue()
        cue.set_editor_property('sound', _load(path))
        cue.set_editor_property('volume', vol)
        cue.set_editor_property('pitch', pitch)
        cue.set_editor_property('pitch_jitter', jitter)
        ds.set_editor_property(prop, cue)
    for prop, value in MUSIC_SETTINGS.items():
        ds.set_editor_property(prop, value)
    ds.set_editor_property('elevator_attenuation', eal.load_asset(ELEVATOR_ATT))
    eal.save_asset(SOUND_SET, False)
    return ds


def build_all():
    build_attenuation()
    ds = build_sound_set()
    table = list(SOUNDS) + list(MUSIC)
    return {k: str(ds.get_editor_property(k).get_editor_property('sound').get_name()) for k in table}
