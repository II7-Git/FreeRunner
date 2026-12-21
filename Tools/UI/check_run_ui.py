# -*- coding: utf-8 -*-
"""PIE 중 게임 UI 상태를 글자로 확인한다 (화면 캡처 도구가 UMG를 찍지 못할 때).

exec(open(r'D:/UnrealProject/FreeRunner/Tools/UI/check_run_ui.py', encoding='utf-8').read())
ui_state()  -> {위젯 이름: (보이는지, 글자)}
menu_state() / menu_press(cls, button) / press_pause() / record_rows()  -> 타이틀·일시정지·기록 화면
"""
import unreal


def _live(cls_name):
    for w in unreal.ObjectIterator(unreal.UserWidget):
        if w.get_class().get_name() == cls_name and 'GameInstance' in w.get_path_name():
            return w
    return None


def ui_widgets(cls_name):
    root = _live(cls_name)
    if root is None:
        return {}
    prefix = root.get_path_name() + '.'
    out = {}
    for w in unreal.ObjectIterator(unreal.Widget):
        p = w.get_path_name()
        if p.startswith(prefix):
            out[w.get_name()] = w
    return out


def ui_state():
    res = {}
    for cls in ('WBP_RunHUD_C', 'WBP_Finish_C'):
        root = _live(cls)
        if root is None:
            res[cls] = None
            continue
        res[cls] = {'_root': (str(root.get_visibility()), root.is_in_viewport())}
        for name, w in ui_widgets(cls).items():
            vis = w.is_visible() and w.get_visibility() not in (
                unreal.SlateVisibility.COLLAPSED, unreal.SlateVisibility.HIDDEN)
            text = str(w.get_text()) if isinstance(w, unreal.TextBlock) else ''
            res[cls][name] = (vis, text, round(w.get_render_opacity(), 2))
    return res


def ui_press(button_name):
    """WBP_Finish의 YesButton / NoButton 클릭을 흉내 낸다."""
    w = ui_widgets('WBP_Finish_C').get(button_name)
    w.on_clicked.broadcast()
    return True


# ---------------------------------------------------------------- 메뉴 (2026-12-03)

MENUS = ('WBP_Title_C', 'WBP_Pause_C', 'WBP_Records_C')


def _pie_world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()


def _visible(w):
    return w is not None and w.get_visibility() not in (
        unreal.SlateVisibility.COLLAPSED, unreal.SlateVisibility.HIDDEN)


def menu_state():
    """열린 메뉴, 일시정지 여부, 커서, 주행·도착 화면 보임."""
    world = _pie_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    res = {name: _visible(_live(name)) for name in MENUS}
    res['RunHUD'] = _visible(_live('WBP_RunHUD_C'))
    res['Finish'] = _visible(_live('WBP_Finish_C'))
    res['paused'] = unreal.GameplayStatics.is_game_paused(world)
    res['cursor'] = pc.get_editor_property('show_mouse_cursor') if pc else None
    return res


def menu_press(cls_name, button_name):
    """메뉴 버튼 클릭을 흉내 낸다. 예: menu_press('WBP_Title_C', 'StartButton')"""
    w = ui_widgets(cls_name).get(button_name)
    w.on_clicked.broadcast()
    return True


def press_pause():
    """일시정지 입력(IA_FRPause)을 Enhanced Input에 넣는다 (Esc를 누른 것과 같은 경로, 다음 틱에 처리)."""
    return inject_action('/Game/FreeRunner/Input/IA_FRPause')


def _input_subsystem():
    # Python에는 로컬 플레이어 서브시스템 게터가 없어 객체 목록에서 찾는다 (게임 로컬 플레이어 소속).
    for sub in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem):
        if 'LocalPlayer' in sub.get_path_name() and 'Default__' not in sub.get_path_name():
            return sub
    return None


def inject_action(action_path):
    """입력 액션을 한 번 누른 것처럼 Enhanced Input에 넣는다 (다음 틱에 처리)."""
    _input_subsystem().inject_input_vector_for_action(unreal.load_asset(action_path), unreal.Vector(1, 0, 0), [], [])
    return True


def record_rows():
    """WBP_Records 표에서 보이는 줄의 글자."""
    ws = ui_widgets('WBP_Records_C')
    rows = []
    for i in range(10):
        if not _visible(ws.get('RecRow_%d' % i)):
            continue
        rows.append([str(ws['Rec%d_%s' % (i, k)].get_text()) for k in ('Score', 'Total', 'Parkour', 'Falls', 'Bonus', 'Date')])
    return {'empty': _visible(ws.get('EmptyText')), 'rows': rows}
