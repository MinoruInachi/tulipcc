# wordpad.py
# use lvgl to make a full screen editor with proportional fonts and word wrap
import lvgl as lv
import tulip, time
(H_RES,V_RES) = tulip.screen_size()

# Size of the keyboard button in a compact screen's header.
_KB_BUTTON_W = 64
_KB_BUTTON_H = 44


def _text_height(screen):
    """What the text gets: the screen below the header, less the soft keyboard
    when it is up -- the text area scrolls to keep the cursor in view, so it
    must not reach under the keyboard."""
    if getattr(screen, 'bar', None) is None:
        return V_RES
    h = V_RES - tulip.task_bar_size()[1]
    kb = _soft_kb()
    if kb is not None:
        kb.update_layout()
        h -= kb.get_height()
    return h


def _soft_kb():
    try:
        import ui
        return ui.lv_soft_kb
    except (ImportError, AttributeError):
        return None


def _toggle_keyboard(screen, ta):
    tulip.keyboard(ta)
    kb = _soft_kb()
    if kb is not None:
        # The default face is small for keys under a fingertip on a 4" panel.
        kb.set_style_text_font(lv.font_montserrat_24, 0)
        # The keyboard also closes from its own key, which deletes it.
        kb.add_event_cb(lambda e: _keyboard_closed(ta), lv.EVENT.DELETE, None)
    ta.set_height(_text_height(screen))


def _keyboard_closed(ta):
    try:
        ta.set_height(V_RES - tulip.task_bar_size()[1])
    except lv.LvReferenceError:
        # The app is being torn down and the text went first.
        pass


def _quit(screen):
    # Close the keyboard while the app is still whole: it is a child of the
    # app, and ui would otherwise keep holding it after the app deleted it.
    if _soft_kb() is not None:
        tulip.keyboard()


def _open_keyboard(screen, ta):
    if _soft_kb() is None:
        _toggle_keyboard(screen, ta)


def run(screen):
    screen.set_bg_color(255)
    screen.handle_keyboard=True
    ta = lv.textarea(screen.group)
    ta.set_pos(0,0)
    ta.set_size(H_RES, _text_height(screen))
    ta.set_style_text_font(lv.font_montserrat_24, 0)
    ta.set_style_bg_color(tulip.pal_to_lv(255), lv.PART.MAIN)
    ta.set_style_text_color(tulip.pal_to_lv(0),0)
    ta.set_style_border_color(tulip.pal_to_lv(0), lv.PART.CURSOR | lv.STATE.FOCUSED)
    ta.set_placeholder_text("Type away...")
    if getattr(screen, 'bar', None) is not None:
        # A compact screen (the CoreP4X's 480x480) is touch only, and the task
        # bar's launcher is the only other way to the soft keyboard. Tapping the
        # text brings it up; the button in the header puts it away again.
        bar_h = tulip.task_bar_size()[1]
        button = lv.button(screen.bar)
        button.set_size(_KB_BUTTON_W, _KB_BUTTON_H)
        button.set_pos(H_RES - tulip.task_bar_size()[0] - _KB_BUTTON_W - 8,
                       (bar_h - _KB_BUTTON_H) // 2)
        button.set_style_radius(6, lv.PART.MAIN)
        button.set_style_shadow_width(0, lv.PART.MAIN)
        label = lv.label(button)
        label.set_text(lv.SYMBOL.KEYBOARD)
        label.set_style_text_font(lv.font_montserrat_24, 0)
        label.center()
        button.add_event_cb(lambda e: _toggle_keyboard(screen, ta), lv.EVENT.CLICKED, None)
        ta.add_event_cb(lambda e: _open_keyboard(screen, ta), lv.EVENT.CLICKED, None)
        screen.quit_callback = _quit
    lv.group_focus_obj(ta)
    screen.present()
