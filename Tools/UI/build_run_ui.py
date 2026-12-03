# -*- coding: utf-8 -*-
"""FreeRunner 게임 UI 위젯 블루프린트를 만든다 (에디터 Python, MCP execute_python에서 exec).

만드는 것 (/Game/FreeRunner/UI):
  WBP_RunHUD  (부모 UFRRunHUDWidget) - 오른쪽 아래 기록 시간, 대기 안내, 낙하 배너, 보너스 팝업
  WBP_Finish  (부모 UFRFinishWidget) - FINISH! + 기록, 결과 창 + BACK TO START? YES / NO
  BP_FRHUD    (부모 AFRHUD)         - 위 두 위젯 클래스를 지정
그리고 GM_FR의 HUD 클래스를 BP_FRHUD로 바꾼다.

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
    'white': (1.0, 1.0, 1.0, 1.0),
    'ink': (0.0, 0.0, 0.0, 1.0),
    'panel': (0.02, 0.01, 0.04, 0.82),
    'dim': (0.0, 0.0, 0.0, 0.45),
}

ANIM_FPS = 60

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

    # 오른쪽 아래: [-3s] 01:23.45 / FALLS 0  BONUS 0
    time_box = _add(bp, unreal.VerticalBox, 'TimeBox', root)
    _canvas_slot(time_box, (1, 1), (1, 1), (-56, -40))
    _set_angle(time_box, -3.0)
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

    if not wbs.compile_widget_blueprint(bp):
        raise RuntimeError('WBP_RunHUD 컴파일 실패')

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

def _button(bp, name, parent, label, color):
    btn = _add(bp, unreal.Button, name, parent)
    style = btn.get_editor_property('widget_style')
    for state, tint in (('normal', 0.0), ('hovered', 0.35), ('pressed', 0.6)):
        brush = style.get_editor_property(state)
        brush.set_editor_property('tint_color', unreal.SlateColor(unreal.LinearColor(1, 1, 1, 0.08 + tint)))
        style.set_editor_property(state, brush)
    btn.set_editor_property('widget_style', style)
    _text(bp, name + 'Label', btn, label, 60, color, outline=5, justify='center')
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
    total = _text(bp, 'TotalTimeText', intro, '01:23.45', 96, 'white', outline=6, justify='center', angle=2.0)
    _box_slot(total, 'center', pad=(0, -20, 0, 0))

    panel = _add(bp, unreal.Border, 'ChoicePanel', root)
    _canvas_slot(panel, (0.5, 0.66), (0.5, 0.5))
    panel.set_editor_property('brush_color', _lc('panel'))
    panel.set_editor_property('padding', unreal.Margin(56, 28, 56, 32))
    _pivot_center(panel)
    col = _add(bp, unreal.VerticalBox, 'ChoiceBox', panel)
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
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    eal.save_asset(path, False)

    gm = unreal.load_asset(GAME_MODE)
    gm_cdo = unreal.get_default_object(eal.load_blueprint_class(GAME_MODE))
    gm_cdo.set_editor_property('hud_class', eal.load_blueprint_class(path))
    unreal.BlueprintEditorLibrary.compile_blueprint(gm)
    eal.save_asset(GAME_MODE, False)
    return gm_cdo.get_editor_property('hud_class').get_name()


def build_all():
    build_run_hud()
    build_finish()
    return build_hud_bp()


def rebuild_run_hud():
    """WBP_RunHUD만 다시 만든다. WBP를 지우고 새로 만들면 BP_FRHUD의 클래스 참조가 끊겨
    PIE에서 주행 HUD가 안 생기므로(2026-12-03 확인) build_hud_bp()로 다시 잇는다."""
    build_run_hud()
    return build_hud_bp()


def rebuild_finish():
    """WBP_Finish만 다시 만든다 (rebuild_run_hud와 같은 이유로 BP_FRHUD를 다시 잇는다)."""
    build_finish()
    return build_hud_bp()
