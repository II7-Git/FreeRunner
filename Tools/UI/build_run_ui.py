# -*- coding: utf-8 -*-
"""FreeRunner 게임 UI 위젯 블루프린트를 만든다 (에디터 Python, MCP execute_python에서 exec).

만드는 것 (/Game/FreeRunner/UI):
  WBP_RunHUD  (부모 UFRRunHUDWidget) - 오른쪽 아래 기록 시간, 대기 안내, 낙하 배너, 보너스 팝업,
              파쿠르 동작 만화 효과음 글자 (ActionWordBox/ActionWordText, 2026-12-08)
  WBP_Finish  (부모 UFRFinishWidget) - FINISH! + 기록, 결과 창 + BACK TO START? YES / NO
  WBP_Title   (부모 UFRTitleWidget) - FREE RUNNER + 최고 기록, START / RECORDS / QUIT
  WBP_Pause   (부모 UFRPauseWidget) - PAUSED, RESUME / RESTART / RECORDS / TITLE
  WBP_Records (부모 UFRRecordsWidget) - 코스 상위 10개 표 (Rec{i}_*), 기록 없음 안내, BACK
  BP_FRHUD    (부모 AFRHUD)         - 위 위젯 클래스를 지정
그리고 GM_FR의 HUD 클래스를 BP_FRHUD로 바꾸고, 일시정지 입력 IA_FRPause(Esc·P·패드 Start)를 IMC_FR·PC_FR에 넣는다.
메뉴만 다시 만들 때는 build_menus().

위젯 이름은 C++ BindWidget / BindWidgetAnim 이름과 같아야 한다.
다시 실행하면 위젯 블루프린트를 지우고 새로 만든다 (WBP를 에디터에서 직접 고치지 않는다).

실행:
  exec(open(r'D:/UnrealProject/FreeRunner/Tools/UI/build_run_ui.py', encoding='utf-8').read())
  build_all()
"""
import unreal

UI_DIR = '/Game/FreeRunner/UI'
FONT = '/Game/FreeRunner/UI/Fonts/Font_Bangers.Font_Bangers'
GAME_MODE = '/Game/FreeRunner/Blueprints/GM_FR'

# 미국 카툰 / 펑키 팔레트 (선형 색).
COL = {
    'yellow': (1.0, 0.78, 0.05, 1.0),
    'magenta': (1.0, 0.08, 0.55, 1.0),
    'cyan': (0.05, 0.75, 1.0, 1.0),
    'green': (0.2, 1.0, 0.25, 1.0),
    'red': (1.0, 0.12, 0.06, 1.0),
    'orange': (1.0, 0.35, 0.03, 1.0),
    'white': (1.0, 1.0, 1.0, 1.0),
    'ink': (0.0, 0.0, 0.0, 1.0),
    'panel': (0.02, 0.01, 0.04, 0.82),
    'dim': (0.0, 0.0, 0.0, 0.45),
}

ANIM_FPS = 60

# 효과 글자 뒤 팝아트 말풍선 (Tools/FX/build_comic.py가 만든다).
UI_BURST_MATERIAL = '/Game/FreeRunner/UI/Materials/M_FR_UI_ComicBurst'
ACTION_BURST_SIZE = (440, 270)

wbs = unreal.get_editor_subsystem(unreal.WidgetBlueprintEditorSubsystem)
eal = unreal.EditorAssetLibrary


def _lc(name):
    r, g, b, a = COL[name]
    return unreal.LinearColor(r, g, b, a)


def _font(size, outline=4, outline_col='ink'):
    f = unreal.SlateFontInfo()
    f.set_editor_property('font_object', unreal.load_object(None, FONT))
    f.set_editor_property('typeface_font_name', 'Regular')
    f.set_editor_property('size', size)
    o = unreal.FontOutlineSettings()
    o.set_editor_property('outline_size', outline)
    o.set_editor_property('outline_color', _lc(outline_col))
    f.set_editor_property('outline_settings', o)
    return f


def _add(bp, cls, name, parent=None):
    info = wbs.create_and_add_widget(bp, cls, name, parent)
    w = info.widget
    if w is None:
        raise RuntimeError('위젯을 만들지 못함: %s' % name)
    return w


def _text(bp, name, parent, text, size, color, outline=4, justify='right', angle=0.0, shadow=True):
    t = _add(bp, unreal.TextBlock, name, parent)
    t.set_editor_property('text', text)
    t.set_editor_property('font', _font(size, outline))
    t.set_editor_property('color_and_opacity', unreal.SlateColor(_lc(color)))
    t.set_editor_property('justification', {
        'left': unreal.TextJustify.LEFT, 'center': unreal.TextJustify.CENTER,
        'right': unreal.TextJustify.RIGHT}[justify])
    if shadow:
        t.set_editor_property('shadow_offset', unreal.Vector2D(4, 4))
        t.set_editor_property('shadow_color_and_opacity', _lc('ink'))
    if angle:
        _set_angle(t, angle)
    return t


def _set_angle(w, angle):
    tr = w.get_editor_property('render_transform')
    tr.set_editor_property('angle', angle)
    w.set_editor_property('render_transform', tr)


def _canvas_slot(w, anchor, align, pos=(0, 0), size=None):
    s = w.get_editor_property('slot')
    a = unreal.Anchors()
    a.set_editor_property('minimum', unreal.Vector2D(*anchor))
    a.set_editor_property('maximum', unreal.Vector2D(*anchor))
    s.set_anchors(a)
    s.set_alignment(unreal.Vector2D(*align))
    s.set_position(unreal.Vector2D(*pos))
    if size is None:
        s.set_auto_size(True)
    else:
        s.set_size(unreal.Vector2D(*size))
    return s


def _fill_slot(w):
    s = w.get_editor_property('slot')
    a = unreal.Anchors()
    a.set_editor_property('minimum', unreal.Vector2D(0, 0))
    a.set_editor_property('maximum', unreal.Vector2D(1, 1))
    s.set_anchors(a)
    s.set_offsets(unreal.Margin(0, 0, 0, 0))


def _box_slot(w, h_align=None, pad=None):
    s = w.get_editor_property('slot')
    if h_align:
        s.set_horizontal_alignment({
            'left': unreal.HorizontalAlignment.H_ALIGN_LEFT,
            'center': unreal.HorizontalAlignment.H_ALIGN_CENTER,
            'right': unreal.HorizontalAlignment.H_ALIGN_RIGHT,
            'fill': unreal.HorizontalAlignment.H_ALIGN_FILL}[h_align])
    if pad:
        s.set_padding(unreal.Margin(*pad))
    return s


def _pivot_center(w):
    w.set_editor_property('render_transform_pivot', unreal.Vector2D(0.5, 0.5))


def _new_wbp(name, parent_cls):
    path = UI_DIR + '/' + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    bp = wbs.create_widget_blueprint(UI_DIR, name, parent_cls)
    if bp is None:
        raise RuntimeError('위젯 블루프린트를 만들지 못함: ' + name)
    return bp


# ---------------------------------------------------------------- 애니메이션

def _anim(bp, name, length):
    wat = unreal.WidgetAnimationToolset
    info = wat.create_widget_animation(bp, name)
    anim = info.animation
    anim.set_display_rate(unreal.FrameRate(ANIM_FPS, 1))
    wat.set_widget_animation_length(anim, length)
    return anim


def _bind(bp, anim, widget):
    return unreal.WidgetAnimationToolset.add_widget_to_animation(bp, anim, widget)


def _keys(channel, keys):
    """keys: [(초, 값)]"""
    for t, v in keys:
        channel.add_key(unreal.FrameNumber(int(round(t * ANIM_FPS))), v)


def _transform_track(binding, length, **channels):
    """channels: translation_x / translation_y / angle / scale_x / scale_y = [(초, 값)]"""
    track = binding.add_track(unreal.MovieScene2DTransformTrack)
    track.set_property_name_and_path('RenderTransform', 'RenderTransform')
    section = track.add_section()
    section.set_range(0, int(round(length * ANIM_FPS)))
    by_name = {}
    for ch in section.get_all_channels():
        by_name[str(ch.channel_name)] = ch
    names = {
        'translation_x': 'Translation.X', 'translation_y': 'Translation.Y', 'angle': 'Angle',
        'scale_x': 'Scale.X', 'scale_y': 'Scale.Y'}
    for key, keys in channels.items():
        ch = by_name.get(names[key])
        if ch is None:
            raise RuntimeError('2D 변형 채널 없음: %s (있는 것: %s)' % (names[key], list(by_name)))
        _keys(ch, keys)


def _opacity_track(binding, length, keys):
    track = binding.add_track(unreal.MovieSceneFloatTrack)
    track.set_property_name_and_path('RenderOpacity', 'RenderOpacity')
    section = track.add_section()
    section.set_range(0, int(round(length * ANIM_FPS)))
    _keys(section.get_all_channels()[0], keys)


def _scale(keys):
    return {'scale_x': keys, 'scale_y': keys}


# ---------------------------------------------------------------- WBP_RunHUD

# 시간 "MM:SS.cc"를 글자 칸 8개로 나눈다 (TimeChar_0 ~ 7, UFRRunHUDWidget이 이름으로 찾음).
# Bangers는 숫자마다 폭이 달라 한 줄 글자면 1/100초가 바뀔 때 시간 전체가 좌우로 흔들린다.
# 칸 폭(px)은 가장 넓은 숫자('8') 글자 몸통 폭: (글자, 크기, 칸 폭)
# PIE 측정(외곽선 5·그림자 4 포함 원하는 폭): 72pt 숫자 45~63, ':' 33 / 56pt 숫자 38~53, '.' 30.
# 외곽선·그림자는 옆 칸에 겹쳐도 되므로 그만큼 빼서 숫자 사이가 벌어져 보이지 않게 한다.
TIME_CELLS = [
    ('0', 72, 52), ('0', 72, 52), (':', 72, 24), ('0', 72, 52), ('0', 72, 52),
    ('.', 56, 20), ('0', 56, 43), ('0', 56, 43),
]


def _time_cells(bp, row):
    box = _add(bp, unreal.HorizontalBox, 'TimeDigits', row)
    for i, (ch, size, width) in enumerate(TIME_CELLS):
        cell = _add(bp, unreal.SizeBox, 'TimeCell_%d' % i, box)
        cell.set_width_override(width)  # 덮어쓰기 플래그도 함께 켠다
        s = cell.get_editor_property('slot')
        s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_BOTTOM)
        t = _text(bp, 'TimeChar_%d' % i, cell, ch, size, 'yellow', outline=5, justify='center')
        ts = t.get_editor_property('slot')
        ts.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER)
        ts.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_BOTTOM)
    return box


def build_run_hud():
    bp = _new_wbp('WBP_RunHUD', unreal.load_class(None, '/Script/FreeRunner.FRRunHUDWidget'))
    root = _add(bp, unreal.CanvasPanel, 'Root')

    # 오른쪽 아래: [+150] [x1.5] SCORE 12,340 / [-3s] 01:23.45 / FALLS 0  BONUS 0
    time_box = _add(bp, unreal.VerticalBox, 'TimeBox', root)
    _canvas_slot(time_box, (1, 1), (1, 1), (-56, -40))
    _set_angle(time_box, -3.0)
    # 점수 줄 (2026-12-21): 파쿠르 점수 합계, 콤보 배율, 방금 얻은 점수
    score_row = _add(bp, unreal.HorizontalBox, 'ScoreRow', time_box)
    _box_slot(score_row, 'right', pad=(0, 0, 4, -8))
    score_pop = _text(bp, 'ScorePopText', score_row, '+150', 38, 'green', outline=4, justify='right')
    s = _box_slot(score_pop, pad=(0, 0, 14, 0))
    s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    _pivot_center(score_pop)
    combo = _text(bp, 'ComboText', score_row, 'x1.5', 46, 'orange', outline=5, justify='right', angle=-6.0)
    s = _box_slot(combo, pad=(0, 0, 14, 0))
    s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    _pivot_center(combo)
    score = _text(bp, 'ScoreText', score_row, 'SCORE 0', 48, 'magenta', outline=5, justify='right')
    s = _box_slot(score)
    s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_BOTTOM)
    row = _add(bp, unreal.HorizontalBox, 'TimeRow', time_box)
    _box_slot(row, 'right')
    tag = _text(bp, 'BonusTagText', row, '-3s', 40, 'green', justify='right')
    s = _box_slot(tag, pad=(0, 0, 18, 0))
    s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    _pivot_center(tag)
    _time_cells(bp, row)
    _text_stats = _text(bp, 'StatsText', time_box, 'FALLS 0    BONUS 0', 26, 'cyan', outline=3)
    _box_slot(_text_stats, 'right', pad=(0, -6, 6, 0))

    ready = _text(bp, 'ReadyText', root, 'LEAVE THE ROOF TO START!', 44, 'yellow', justify='center', angle=-2.0)
    _canvas_slot(ready, (0.5, 0.14), (0.5, 0.5))

    fall = _text(bp, 'FallText', root, 'FALL +10s', 110, 'red', outline=7, justify='center', angle=-4.0)
    _canvas_slot(fall, (0.5, 0.36), (0.5, 0.5))
    _pivot_center(fall)

    popup = _add(bp, unreal.VerticalBox, 'BonusPopup', root)
    _canvas_slot(popup, (0.5, 0.27), (0.5, 0.5))
    _pivot_center(popup)
    word = _text(bp, 'BonusWordText', popup, 'FUNKY!', 104, 'magenta', outline=7, justify='center', angle=-6.0)
    _box_slot(word, 'center')
    secs = _text(bp, 'BonusSecondsText', popup, '-3s', 64, 'green', outline=6, justify='center', angle=4.0)
    _box_slot(secs, 'center', pad=(0, -18, 0, 0))

    # 만화 효과음 글자 ("BOING!"): 캔버스 왼쪽 위 기준 + 가운데 정렬. 위치·기울기·색은 C++이 띄울 때 정한다.
    # 바깥 상자는 C++이 기울이고, 애니메이션은 안쪽 글자만 움직인다 (같은 위젯이면 애니메이션이 각도를 덮는다).
    # 2026-12-13 팝아트 개편: 글자 뒤에 동작 색 폭발 말풍선(망점·잉크 외곽선·그림자, M_FR_UI_ComicBurst — 색은 C++이
    # 넣는다), 글자는 흰색 + 굵은 잉크 외곽선 + 잉크 그림자. 말풍선과 글자는 따로 튀어나와 겹쳐 흔들린다.
    action_box = _add(bp, unreal.Overlay, 'ActionWordBox', root)
    _canvas_slot(action_box, (0, 0), (0.5, 0.5), (400, 300))
    _pivot_center(action_box)
    burst = _add(bp, unreal.Image, 'ActionWordBurst', action_box)
    brush = burst.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(UI_BURST_MATERIAL))
    brush.set_editor_property('image_size', unreal.Vector2D(*ACTION_BURST_SIZE))
    burst.set_editor_property('brush', brush)
    bslot = burst.get_editor_property('slot')
    bslot.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER)
    bslot.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    _pivot_center(burst)
    action = _text(bp, 'ActionWordText', action_box, 'BOING!', 84, 'white', outline=8, justify='center')
    action.set_editor_property('shadow_offset', unreal.Vector2D(7, 7))
    aslot = action.get_editor_property('slot')
    aslot.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER)
    aslot.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    _pivot_center(action)
    # 글자 밑 얻은 점수 "+150 x1.5" (2026-12-21): 말풍선 아래 끝에 걸쳐 둔다.
    points = _text(bp, 'ActionPointsText', action_box, '+150 x1.5', 44, 'yellow', outline=5, justify='center')
    pslot = points.get_editor_property('slot')
    pslot.set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER)
    pslot.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_BOTTOM)
    pslot.set_padding(unreal.Margin(0, 0, 0, -26))
    _pivot_center(points)

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_RunHUD 컴파일 실패')

    # 효과음 글자: 쾅 튀어나와 흔들리고 → 살짝 커지며 떠올라 사라짐 (0.75초)
    L = 0.75
    a = _anim(bp, 'ActionWordAnim', L)
    b = _bind(bp, a, action)
    _transform_track(b, L,
                     angle=[(0, -10), (0.08, 6), (0.16, -3), (0.24, 0)],
                     translation_y=[(0, 20), (0.08, 0), (0.5, -10), (L, -45)],
                     **_scale([(0, 0.1), (0.08, 1.45), (0.16, 0.9), (0.24, 1.05), (0.32, 1.0), (L, 1.15)]))
    _opacity_track(b, L, [(0, 0.0), (0.04, 1.0), (0.5, 1.0), (L, 0.0)])
    # 말풍선: 글자보다 한 박자 먼저 크게 터지고, 반대로 살짝 돌며, 가로·세로가 번갈아 찌그러진다.
    b = _bind(bp, a, burst)
    _transform_track(b, L,
                     angle=[(0, 14), (0.07, -6), (0.15, 3), (0.24, 0), (L, -4)],
                     translation_y=[(0, 20), (0.08, 0), (0.5, -10), (L, -45)],
                     scale_x=[(0, 0.2), (0.06, 1.3), (0.13, 0.88), (0.2, 1.06), (0.3, 1.0), (L, 1.2)],
                     scale_y=[(0, 0.2), (0.06, 1.1), (0.13, 1.08), (0.2, 0.96), (0.3, 1.0), (L, 1.2)])
    _opacity_track(b, L, [(0, 0.0), (0.03, 1.0), (0.48, 1.0), (L, 0.0)])
    # 점수: 글자보다 조금 늦게 톡 튀어나와 함께 떠오른다.
    b = _bind(bp, a, points)
    _transform_track(b, L,
                     angle=[(0, 0), (L, 0)],
                     translation_y=[(0, 10), (0.12, 0), (0.5, -10), (L, -45)],
                     **_scale([(0, 0.2), (0.1, 0.2), (0.18, 1.3), (0.26, 1.0), (L, 1.1)]))
    _opacity_track(b, L, [(0, 0.0), (0.1, 0.0), (0.14, 1.0), (0.5, 1.0), (L, 0.0)])

    # 점수 옆 +150: 톡 튀고 0.9초 뒤 사라짐
    L = 1.1
    a = _anim(bp, 'ScorePopAnim', L)
    b = _bind(bp, a, score_pop)
    _transform_track(b, L, translation_y=[(0, 10), (0.12, 0), (L, -12)],
                     **_scale([(0, 1.7), (0.12, 0.9), (0.22, 1.0)]))
    _opacity_track(b, L, [(0, 1.0), (0.8, 1.0), (L, 0.0)])

    # 콤보 배율: 오를 때마다 쾅 커졌다 자리 잡음 (사라지는 것은 C++이 숨김)
    L = 0.3
    a = _anim(bp, 'ComboPopAnim', L)
    b = _bind(bp, a, combo)
    _transform_track(b, L, angle=[(0, -16), (0.12, 2), (L, -6)],
                     **_scale([(0, 1.9), (0.12, 0.9), (0.2, 1.05), (L, 1.0)]))

    # 보너스 팝업: 튀어나와 크게 → 흔들리며 자리 잡고 → 위로 떠오르며 사라짐 (1.3초)
    L = 1.3
    a = _anim(bp, 'BonusPopupAnim', L)
    b = _bind(bp, a, popup)
    _transform_track(b, L,
                     angle=[(0, -18), (0.12, 8), (0.22, -5), (0.32, 3), (0.42, 0)],
                     translation_y=[(0, 30), (0.12, 0), (0.95, 0), (L, -70)],
                     **_scale([(0, 0.2), (0.12, 1.35), (0.22, 0.92), (0.32, 1.06), (0.42, 1.0), (L, 1.1)]))
    _opacity_track(b, L, [(0, 0.0), (0.06, 1.0), (0.95, 1.0), (L, 0.0)])

    # 타이머 옆 -3s: 톡 튀고 1.5초 뒤 사라짐
    L = 1.6
    a = _anim(bp, 'BonusTagAnim', L)
    b = _bind(bp, a, tag)
    _transform_track(b, L, **_scale([(0, 1.8), (0.15, 0.9), (0.25, 1.0)]))
    _opacity_track(b, L, [(0, 1.0), (1.2, 1.0), (L, 0.0)])

    # 낙하 배너: 쾅 하고 찍힘
    L = 0.35
    a = _anim(bp, 'FallAnim', L)
    b = _bind(bp, a, fall)
    _transform_track(b, L, angle=[(0, -12), (0.15, -3), (0.25, -5), (L, -4)],
                     **_scale([(0, 2.4), (0.15, 0.9), (0.25, 1.05), (L, 1.0)]))
    _opacity_track(b, L, [(0, 0.0), (0.08, 1.0)])

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_RunHUD 컴파일 실패 (애니메이션)')
    eal.save_asset(UI_DIR + '/WBP_RunHUD', False)
    return bp


# ---------------------------------------------------------------- WBP_Finish

BUTTON_HOVER_SOUND = '/Game/Free_UI/CUE/Minimalist3_Cue'
BUTTON_PRESS_SOUND = '/Game/Free_UI/CUE/Modern2_Cue'


def _button(bp, name, parent, label, color, size=60):
    btn = _add(bp, unreal.Button, name, parent)
    style = btn.get_editor_property('widget_style')
    for state, tint in (('normal', 0.0), ('hovered', 0.35), ('pressed', 0.6)):
        brush = style.get_editor_property(state)
        brush.set_editor_property('tint_color', unreal.SlateColor(unreal.LinearColor(1, 1, 1, 0.08 + tint)))
        style.set_editor_property(state, brush)
    # 메뉴 버튼 소리 (Tools/Audio/build_sounds.py 표, UI 소리라 일시정지 중에도 난다)
    for prop, path in (('hovered_slate_sound', BUTTON_HOVER_SOUND), ('pressed_slate_sound', BUTTON_PRESS_SOUND)):
        sound = eal.load_asset(path)
        if sound is not None:
            slate_sound = unreal.SlateSound()
            slate_sound.set_editor_property('resource_object', sound)
            style.set_editor_property(prop, slate_sound)
    btn.set_editor_property('widget_style', style)
    _text(bp, name + 'Label', btn, label, size, color, outline=5, justify='center')
    return btn


def build_finish():
    bp = _new_wbp('WBP_Finish', unreal.load_class(None, '/Script/FreeRunner.FRFinishWidget'))
    root = _add(bp, unreal.CanvasPanel, 'Root')

    dim = _add(bp, unreal.Border, 'Dim', root)
    _fill_slot(dim)
    dim.set_editor_property('brush_color', _lc('dim'))

    intro = _add(bp, unreal.VerticalBox, 'IntroBox', root)
    _canvas_slot(intro, (0.5, 0.26), (0.5, 0.5))
    _pivot_center(intro)
    title = _text(bp, 'FinishTitleText', intro, 'FINISH!', 150, 'yellow', outline=8, justify='center', angle=-5.0)
    _box_slot(title, 'center')
    # 2026-12-21: 점수를 크게, 기록 시간은 그 아래
    score = _text(bp, 'TotalScoreText', intro, '12,340 PTS', 96, 'magenta', outline=6, justify='center', angle=2.0)
    _box_slot(score, 'center', pad=(0, -20, 0, 0))
    total = _text(bp, 'TotalTimeText', intro, '01:23.45', 64, 'white', outline=5, justify='center', angle=-1.0)
    _box_slot(total, 'center', pad=(0, -10, 0, 0))

    panel = _add(bp, unreal.Border, 'ChoicePanel', root)
    _canvas_slot(panel, (0.5, 0.66), (0.5, 0.5))
    panel.set_editor_property('brush_color', _lc('panel'))
    panel.set_editor_property('padding', unreal.Margin(56, 28, 56, 32))
    _pivot_center(panel)
    col = _add(bp, unreal.VerticalBox, 'ChoiceBox', panel)
    score_bd = _text(bp, 'ScoreBreakdownText', col, 'TIME 7,200  +  PARKOUR 5,140  (32 MOVES)', 34, 'yellow',
                     outline=3, justify='center')
    _box_slot(score_bd, 'center', pad=(0, 0, 0, 4))
    breakdown = _text(bp, 'BreakdownText', col, 'RUN 01:20.45    FALLS 1 (+10s)    BONUS 2 (-6s)', 30, 'cyan',
                      outline=3, justify='center')
    _box_slot(breakdown, 'center')
    rank = _text(bp, 'RankText', col, 'NEW BEST!', 40, 'magenta', outline=4, justify='center', angle=-2.0)
    _box_slot(rank, 'center', pad=(0, 6, 0, 10))
    prompt = _text(bp, 'PromptText', col, 'BACK TO START?', 64, 'yellow', outline=5, justify='center')
    _box_slot(prompt, 'center', pad=(0, 6, 0, 8))
    row = _add(bp, unreal.HorizontalBox, 'ButtonRow', col)
    _box_slot(row, 'center')
    yes = _button(bp, 'YesButton', row, 'YES', 'green')
    _box_slot(yes, pad=(0, 0, 40, 0))
    no = _button(bp, 'NoButton', row, 'NO', 'red')

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Finish 컴파일 실패')

    # FINISH!: 크게 튀어나와 흔들리며 자리 잡음
    L = 0.6
    a = _anim(bp, 'IntroAnim', L)
    b = _bind(bp, a, intro)
    _transform_track(b, L, angle=[(0, -20), (0.16, 8), (0.28, -4), (0.4, 2), (L, 0)],
                     **_scale([(0, 0.1), (0.16, 1.3), (0.28, 0.9), (0.4, 1.05), (L, 1.0)]))
    _opacity_track(b, L, [(0, 0.0), (0.08, 1.0)])
    b = _bind(bp, a, dim)
    _opacity_track(b, L, [(0, 0.0), (0.3, 1.0)])

    # 결과 창: 아래에서 올라오며 나타남
    L = 0.3
    a = _anim(bp, 'ChoiceAnim', L)
    b = _bind(bp, a, panel)
    _transform_track(b, L, translation_y=[(0, 80), (0.2, -6), (L, 0)],
                     **_scale([(0, 0.85), (0.2, 1.03), (L, 1.0)]))
    _opacity_track(b, L, [(0, 0.0), (0.15, 1.0)])

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Finish 컴파일 실패 (애니메이션)')
    eal.save_asset(UI_DIR + '/WBP_Finish', False)
    return bp


# ---------------------------------------------------------------- 메뉴 (WBP_Title / WBP_Pause / WBP_Records)

def _menu_buttons(bp, parent, buttons, size=64):
    """세로 버튼 줄. buttons: [(이름, 글자, 색)]"""
    col = _add(bp, unreal.VerticalBox, 'MenuButtons', parent)
    for name, label, color in buttons:
        btn = _button(bp, name, col, label, color, size)
        _box_slot(btn, 'fill', pad=(0, 4, 0, 4))
    return col


def _open_anim(bp, widget, from_y=60):
    """메뉴 등장: 아래에서 튀어 오르며 나타남 (OpenAnim, UFRMenuWidget이 연다)."""
    L = 0.3
    a = _anim(bp, 'OpenAnim', L)
    b = _bind(bp, a, widget)
    _transform_track(b, L, translation_y=[(0, from_y), (0.2, -6), (L, 0)],
                     **_scale([(0, 0.85), (0.2, 1.03), (L, 1.0)]))
    _opacity_track(b, L, [(0, 0.0), (0.12, 1.0)])


def build_title():
    bp = _new_wbp('WBP_Title', unreal.load_class(None, '/Script/FreeRunner.FRTitleWidget'))
    root = _add(bp, unreal.CanvasPanel, 'Root')
    dim = _add(bp, unreal.Border, 'Dim', root)
    _fill_slot(dim)
    dim.set_editor_property('brush_color', unreal.LinearColor(0, 0, 0, 0.3))

    box = _add(bp, unreal.VerticalBox, 'TitleBox', root)
    _canvas_slot(box, (0.5, 0.5), (0.5, 0.5))
    _pivot_center(box)
    logo = _text(bp, 'LogoText', box, 'FREE RUNNER', 180, 'yellow', outline=9, justify='center', angle=-5.0)
    _box_slot(logo, 'center')
    sub = _text(bp, 'SubText', box, 'ROOFTOP RUN TO THE BEACON!', 40, 'cyan', outline=4, justify='center', angle=2.0)
    _box_slot(sub, 'center', pad=(0, -24, 0, 4))
    best = _text(bp, 'BestText', box, 'BEST 12,340 PTS  /  03:58.12', 44, 'magenta', outline=4, justify='center', angle=-2.0)
    _box_slot(best, 'center', pad=(0, 0, 0, 18))
    btns = _menu_buttons(bp, box, [('StartButton', 'START', 'green'), ('RecordsButton', 'RECORDS', 'cyan'),
                                   ('QuitButton', 'QUIT', 'red')])
    _box_slot(btns, 'center')

    hint = _text(bp, 'HintText', root, 'ESC / P  PAUSE      R  RESTART', 28, 'white', outline=3, justify='center')
    _canvas_slot(hint, (0.5, 1.0), (0.5, 1.0), (0, -36))

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Title 컴파일 실패')
    _open_anim(bp, box)
    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Title 컴파일 실패 (애니메이션)')
    eal.save_asset(UI_DIR + '/WBP_Title', False)
    return bp


def build_pause():
    bp = _new_wbp('WBP_Pause', unreal.load_class(None, '/Script/FreeRunner.FRPauseWidget'))
    root = _add(bp, unreal.CanvasPanel, 'Root')
    dim = _add(bp, unreal.Border, 'Dim', root)
    _fill_slot(dim)
    dim.set_editor_property('brush_color', _lc('dim'))

    panel = _add(bp, unreal.Border, 'PausePanel', root)
    _canvas_slot(panel, (0.5, 0.5), (0.5, 0.5))
    panel.set_editor_property('brush_color', _lc('panel'))
    panel.set_editor_property('padding', unreal.Margin(80, 24, 80, 36))
    _pivot_center(panel)
    col = _add(bp, unreal.VerticalBox, 'PauseBox', panel)
    title = _text(bp, 'PauseTitleText', col, 'PAUSED', 120, 'magenta', outline=7, justify='center', angle=-4.0)
    _box_slot(title, 'center', pad=(0, 0, 0, 12))
    btns = _menu_buttons(bp, col, [('ResumeButton', 'RESUME', 'green'), ('RestartButton', 'RESTART', 'yellow'),
                                   ('RecordsButton', 'RECORDS', 'cyan'), ('TitleButton', 'TITLE', 'red')], 56)
    _box_slot(btns, 'fill')

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Pause 컴파일 실패')
    _open_anim(bp, panel)
    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Pause 컴파일 실패 (애니메이션)')
    eal.save_asset(UI_DIR + '/WBP_Pause', False)
    return bp


# 기록 표 칸: (이름 꼬리, 머리글, 폭 px, 글자 크기, 색). 줄 i의 칸 이름은 Rec{i}_{꼬리} (UFRRecordsWidget이 찾음).
RECORD_COLS = [
    ('Rank', '#', 90, 40, 'magenta'),
    ('Score', 'SCORE', 220, 44, 'yellow'),
    ('Total', 'TIME', 200, 36, 'white'),
    ('Parkour', 'PARKOUR', 190, 34, 'white'),
    ('Falls', 'FALLS', 130, 34, 'white'),
    ('Bonus', 'BONUS', 130, 34, 'white'),
    ('Date', 'DATE', 220, 30, 'cyan'),
]
RECORD_ROWS = 10


def _record_cell(bp, row, name, text, width, size, color):
    cell = _add(bp, unreal.SizeBox, name + 'Cell', row)
    cell.set_width_override(width)
    s = cell.get_editor_property('slot')
    s.set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_CENTER)
    t = _text(bp, name, cell, text, size, color, outline=3, justify='center', shadow=False)
    t.get_editor_property('slot').set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_CENTER)
    return t


def build_records():
    bp = _new_wbp('WBP_Records', unreal.load_class(None, '/Script/FreeRunner.FRRecordsWidget'))
    root = _add(bp, unreal.CanvasPanel, 'Root')
    dim = _add(bp, unreal.Border, 'Dim', root)
    _fill_slot(dim)
    dim.set_editor_property('brush_color', _lc('dim'))

    panel = _add(bp, unreal.Border, 'RecordsPanel', root)
    _canvas_slot(panel, (0.5, 0.5), (0.5, 0.5))
    panel.set_editor_property('brush_color', _lc('panel'))
    panel.set_editor_property('padding', unreal.Margin(56, 20, 56, 28))
    _pivot_center(panel)
    col = _add(bp, unreal.VerticalBox, 'RecordsBox', panel)
    title = _text(bp, 'RecordsTitleText', col, 'RECORDS', 110, 'yellow', outline=7, justify='center', angle=-3.0)
    _box_slot(title, 'center', pad=(0, 0, 0, 6))

    table = _add(bp, unreal.VerticalBox, 'RecordTable', col)
    _box_slot(table, 'center')
    head = _add(bp, unreal.HorizontalBox, 'RecHeader', table)
    _box_slot(head, pad=(0, 0, 0, 6))
    for key, label, width, size, color in RECORD_COLS:
        _record_cell(bp, head, 'Head_' + key, label, width, 30, 'cyan')
    for i in range(RECORD_ROWS):
        row = _add(bp, unreal.HorizontalBox, 'RecRow_%d' % i, table)
        for key, label, width, size, color in RECORD_COLS:
            text = '#%d' % (i + 1) if key == 'Rank' else {'Score': '12,340', 'Total': '03:58.12', 'Parkour': '5,140', 'Falls': '1',
                                                         'Bonus': '4', 'Date': '2026.12.03'}[key]
            _record_cell(bp, row, 'Rec%d_%s' % (i, key), text, width, size, color)

    empty = _text(bp, 'EmptyText', col, 'NO RECORDS YET - GO RUN!', 56, 'magenta', outline=5, justify='center',
                  angle=-2.0)
    _box_slot(empty, 'center', pad=(0, 20, 0, 20))

    back = _button(bp, 'BackButton', col, 'BACK', 'green', 56)
    _box_slot(back, 'center', pad=(0, 14, 0, 0))

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Records 컴파일 실패')
    _open_anim(bp, panel)
    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_Records 컴파일 실패 (애니메이션)')
    eal.save_asset(UI_DIR + '/WBP_Records', False)
    return bp


# ---------------------------------------------------------------- 일시정지 입력 (IA_FRPause, IMC_FR, PC_FR)

INPUT_DIR = '/Game/FreeRunner/Input'
PLAYER_CONTROLLER = '/Game/FreeRunner/Blueprints/PC_FR'
# PIE에서는 Esc가 플레이 종료 단축키라 P도 함께 묶는다. 패드는 Start(오른쪽 특수 버튼).
PAUSE_KEYS = ['Escape', 'P', 'Gamepad_Special_Right']


def build_pause_input():
    path = INPUT_DIR + '/IA_FRPause'
    if not eal.does_asset_exist(path):
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            'IA_FRPause', INPUT_DIR, unreal.InputAction, unreal.InputAction_Factory())
    ia = unreal.load_asset(path)
    ia.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)
    ia.set_editor_property('trigger_when_paused', True)  # 일시정지 중에도 다시 눌러 풀 수 있게
    eal.save_asset(path, False)

    imc = unreal.load_asset(INPUT_DIR + '/IMC_FR')
    imc.unmap_all_keys_from_action(ia)
    for name in PAUSE_KEYS:
        key = unreal.Key()
        key.set_editor_property('key_name', name)
        imc.map_key(ia, key)
    eal.save_asset(INPUT_DIR + '/IMC_FR', False)

    pc = unreal.load_asset(PLAYER_CONTROLLER)
    cdo = unreal.get_default_object(eal.load_blueprint_class(PLAYER_CONTROLLER))
    cdo.set_editor_property('pause_action', ia)
    unreal.BlueprintEditorLibrary.compile_blueprint(pc)
    eal.save_asset(PLAYER_CONTROLLER, False)
    return [str(m.get_editor_property('key').get_editor_property('key_name'))
            for m in imc.get_editor_property('default_key_mappings').get_editor_property('mappings')]


# ---------------------------------------------------------------- BP_FRHUD, GM_FR

def build_hud_bp():
    path = UI_DIR + '/BP_FRHUD'
    if not eal.does_asset_exist(path):
        f = unreal.BlueprintFactory()
        f.set_editor_property('parent_class', unreal.load_class(None, '/Script/FreeRunner.FRHUD'))
        unreal.AssetToolsHelpers.get_asset_tools().create_asset('BP_FRHUD', UI_DIR, unreal.Blueprint, f)
    bp = unreal.load_asset(path)
    cdo = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    cdo.set_editor_property('run_hud_class', eal.load_blueprint_class(UI_DIR + '/WBP_RunHUD'))
    cdo.set_editor_property('finish_class', eal.load_blueprint_class(UI_DIR + '/WBP_Finish'))
    for prop, name in (('title_class', 'WBP_Title'), ('pause_class', 'WBP_Pause'), ('records_class', 'WBP_Records')):
        if eal.does_asset_exist(UI_DIR + '/' + name):
            cdo.set_editor_property(prop, eal.load_blueprint_class(UI_DIR + '/' + name))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_asset(path, False)

    gm = unreal.load_asset(GAME_MODE)
    gm_cdo = unreal.get_default_object(eal.load_blueprint_class(GAME_MODE))
    gm_cdo.set_editor_property('hud_class', eal.load_blueprint_class(path))
    unreal.BlueprintEditorLibrary.compile_blueprint(gm)
    eal.save_asset(GAME_MODE, False)
    return gm_cdo.get_editor_property('hud_class').get_name()


def build_menus():
    """타이틀·일시정지·기록 화면과 일시정지 입력만 다시 만든다 (BP_FRHUD를 다시 잇는다)."""
    build_title()
    build_pause()
    build_records()
    keys = build_pause_input()
    return build_hud_bp(), keys


def build_all():
    build_run_hud()
    build_finish()
    return build_menus()


def rebuild_run_hud():
    """WBP_RunHUD만 다시 만든다. WBP를 지우고 새로 만들면 BP_FRHUD의 클래스 참조가 끊겨
    PIE에서 주행 HUD가 안 생기므로(2026-12-03 확인) build_hud_bp()로 다시 잇는다."""
    build_run_hud()
    return build_hud_bp()


def rebuild_finish():
    """WBP_Finish만 다시 만든다 (rebuild_run_hud와 같은 이유로 BP_FRHUD를 다시 잇는다)."""
    build_finish()
    return build_hud_bp()
