# editor.py
# Tulip C editor wrapped in UIScreen.
# One day (not today), we should re-write the editor in pure python here too (still using the TFB)
# That will let us do LVGL stuff for saving/searching/etc

import tulip
editor = None
# Buttons in a compact screen's header (the CoreP4X's 480x480 is touch only):
# the soft keyboard, and save. The cursor keys are on the soft keyboard.
_HEADER_BUTTON_W = 52
_HEADER_BUTTON_H = 44
_HEADER_BUTTON_GAP = 4
_HEADER_X = 88
# True while edit() is still constructing the Editor. See activate_editor_cb.
_starting = False


def draw(screen):
    """Nudge the task bar buttons after the TFB switch painted over them.

    Takes the screen rather than reaching for the module global: this is
    deferred out of present(), which runs inside Editor.__init__, so it can
    fire before edit() has assigned `editor` at all. Both buttons are also
    legitimately None -- alttab only exists while more than one app is
    running, and neither is made before draw_task_bar() has run. Either way
    the AttributeError came out of a deferred call, which at the time printed
    and swallowed it, so the buttons quietly never got redrawn.
    """
    for button in (screen.alttab_button, screen.quit_button) + tuple(screen.header_buttons):
        if button is not None:
            button.invalidate()


def _close_keyboard():
    try:
        import ui
        if ui.lv_soft_kb is not None:
            tulip.keyboard()
    except (ImportError, AttributeError):
        pass

class Editor(tulip.UIScreen):
    def __init__(self, filename):
        self.filename = filename
        # Make sure to turn off the offsets for the task bar
        super().__init__('edit', bg_color=36, keep_tfb=True, offset_x=0, offset_y=0)
        self.quit_callback = self.quit_editor_cb
        self.deactivate_callback = self.deactivate_editor_cb
        self.activate_callback = self.activate_editor_cb
        self.tfb_resize_callback = self.tfb_resized_cb
        self.first_run = True
        self.header_buttons = []
        if self.bar is not None:
            self._add_header_buttons()
        self.present()
        self._add_task_bar_keyboard()

    def _add_task_bar_keyboard(self):
        # A touch screen with room to spare (the Tab5) has no header, only the
        # task bar floating at the top right -- and the soft keyboard is opened
        # from the launcher, which only the REPL has. So the editor puts a
        # keyboard button in the task bar, left of quit.
        import ui
        if self.bar is not None or self.quit_button is None or not ui.touch_first():
            return
        import lvgl as lv
        button = lv.button(self.group)
        button.set_style_radius(0, lv.PART.MAIN)
        button.set_style_shadow_width(0, lv.PART.MAIN)
        label = lv.label(button)
        label.set_text(lv.SYMBOL.KEYBOARD)
        ui._style_task_bar_button(button, label)
        button.align_to(self.quit_button, lv.ALIGN.OUT_LEFT_MID, 0, 0)
        button.add_event_cb(lambda e: tulip.keyboard(), lv.EVENT.CLICKED, None)
        self.header_buttons.append(button)

    def _add_header_buttons(self):
        import lvgl as lv
        bar_h = tulip.task_bar_size()[1]
        x = _HEADER_X
        # (symbol, key sent): ctrl-X saves, or asks for a name first.
        for symbol, key in ((lv.SYMBOL.KEYBOARD, None), (lv.SYMBOL.SAVE, 24)):
            button = lv.button(self.bar)
            button.set_size(_HEADER_BUTTON_W, _HEADER_BUTTON_H)
            button.set_pos(x, (bar_h - _HEADER_BUTTON_H) // 2)
            button.set_style_radius(6, lv.PART.MAIN)
            button.set_style_shadow_width(0, lv.PART.MAIN)
            label = lv.label(button)
            label.set_text(symbol)
            label.set_style_text_font(lv.font_montserrat_24, 0)
            label.center()
            if key is None:
                button.add_event_cb(lambda e: tulip.keyboard(), lv.EVENT.CLICKED, None)
            else:
                button.add_event_cb(lambda e, key=key: tulip.key_send(key), lv.EVENT.CLICKED, None)
            self.header_buttons.append(button)
            x += _HEADER_BUTTON_W + _HEADER_BUTTON_GAP

    def tfb_resized_cb(self, screen):
        # The soft keyboard came up or went away: the console has a different
        # number of rows, so the status line moves and the cursor may now be
        # under the keyboard. activate_editor() repaints and scrolls to it.
        if not self.first_run and self.active:
            tulip.activate_editor()

    def deactivate_editor_cb(self, screen):
        # The keyboard is a child of this screen: put it away while the
        # console is still the editor's, or the REPL would come back with its
        # rows cut short under a keyboard that is no longer on show.
        _close_keyboard()
        tulip.keyboard_callback()
        tulip.tfb_restore()
 

    def quit_editor_cb(self, screen):
        tulip.deinit_editor()

    def activate_editor_cb(self,screen):
        # When edit() is typed at the REPL, the REPL prints its >>> prompt as soon
        # as edit() returns, onto whatever the TFB shows by then. present() only
        # defers this callback, but the defer queue is drained by scheduled
        # callbacks, and MicroPython runs those between bytecodes -- so when
        # LVGL's render of the new screen is slow (about 0.4s on Tab5) this whole
        # activation, paint included, ran inside edit(), and the prompt then
        # landed on the editor's first line. Wait until edit() has returned, so
        # the prompt is already out and tfb_save() keeps it for the way back.
        if _starting:
            tulip.defer(self.activate_editor_cb, screen, 50)
            return
        # Only load in the file on first run
        tulip.tfb_save()
        if(self.first_run):
            self.first_run = False
            if(self.filename is None):
                tulip.run_editor()
            else:
                tulip.run_editor(self.filename)

        tulip.keyboard_callback(tulip.key_editor)
        # The TFB switches over, but the REPL will print >>> after this runs, 
        # overwriting the first line. So wait a bit and activate then
        tulip.defer(tulip.activate_editor, None, 50)
        # And because of the TFB clearing, the buttons may get destroyed, so re-draw them
        tulip.defer(draw, screen, 100)

# Launch the tulip editor as a UIScreen
def edit(filename=None):
    global editor, _starting
    if 'edit' in tulip.running_apps:
        print("Editor already running.")
        return
    else:
        _starting = True
        try:
            editor = Editor(filename)
        finally:
            _starting = False
