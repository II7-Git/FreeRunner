# -*- coding: utf-8 -*-
"""PIE 중 게임 UI 상태를 글자로 확인한다 (화면 캡처 도구가 UMG를 찍지 못할 때).

exec(open(r'D:/UnrealProject/FreeRunner/Tools/UI/check_run_ui.py', encoding='utf-8').read())
ui_state()  -> {위젯 이름: (보이는지, 글자)}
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
