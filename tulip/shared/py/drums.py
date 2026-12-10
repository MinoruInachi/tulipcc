# drums.py
# lvgl drum machine for Tulip

import tulip
from tulip import (UIScreen, UIElement, pal_to_lv, lv_depad, lv, frame_callback,
                   ticks_ms, seq_ticks, touch_px, touch_first)
import amy
import sequencer
from patches import drumkit

# Use AMY synths starting at this number (avoid MIDI channels and system synth)
_BASE_SYNTH = 20

# The step buttons are what you actually play this machine on, and 30x40 under a
# 10px LED is a mouse target rather than a finger one. Everything in a row is
# laid out from these, so they are what decides whether sixteen steps, a preset
# menu and three knobs still fit across the panel -- the sizes below come to
# 1233px of a 1280 one, and to exactly the old numbers at 1024.
_LED_SIZE = touch_px(10, 14)
_KNOB_SIZE = touch_px(50, 62)
_KNOB_GAP = 15
_DROPDOWN_W = touch_px(100, 160)
_DROPDOWN_H = touch_px(40, 52)
_ROW_FONT = lv.font_tulip_15 if touch_first() else None

# 480x480 (the CoreP4X): sixteen steps and three knobs are a 1233px row. Each
# row keeps its preset menu on the left, and the rest of it shows one of three
# pages -- steps 1-8, steps 9-16, or the knobs -- switched from tabs in the
# app's header. Decided at import, because the switch size is a class attribute.
_COMPACT = getattr(tulip, 'compact_screen', lambda: False)()
_C_MARGIN = 4
_C_DROPDOWN_W = 132
_C_DROPDOWN_H = 48
_C_STEPS = 8
# Left edge of the step (or knob) area within a row.
_C_STEP_X = _C_DROPDOWN_W + 6
_C_STEP_PITCH = (tulip.screen_size()[0] - 2 * _C_MARGIN - _C_STEP_X) // _C_STEPS
_C_KNOB_SIZE = 46
_C_LED_STRIP_H = 22
_C_ROW_H = 57
LV_FLAG_HIDDEN = getattr(lv.obj.FLAG, 'HIDDEN', 1)


def _c_knob_x(i):
    """Left edge of knob i in a compact row: centred in thirds of the step area."""
    third = (_C_STEPS * _C_STEP_PITCH) // 3
    return _C_STEP_X + i * third + (third - _C_KNOB_SIZE) // 2

# A single drum machine switch with LED
class DrumSwitch(UIElement):
    led_off_color = 255
    led_on_color = 224
    # R O Y W 808 colors
    switch_colors = [128,208,248,255]
    button_width = _C_STEP_PITCH - 6 if _COMPACT else touch_px(30, 42)
    button_height = 38 if _COMPACT else touch_px(40, 56)
    # The coloured strip above the button that carries its LED.
    top_height = 14 if _COMPACT else 20

    def __init__(self, row, col, synth, switch_color_idx=0):
        super().__init__() 
        self.row = row
        self.col = col
        self.synth = synth
        self.sequencer_event = None
        if _COMPACT:
            self.group.set_size(DrumSwitch.button_width, DrumSwitch.top_height + DrumSwitch.button_height)
        else:
            self.group.set_size(DrumSwitch.button_width+10,DrumSwitch.button_height+25)
        lv_depad(self.group)

        top_rect = lv.obj(self.group)
        top_rect.set_style_bg_color(pal_to_lv(DrumSwitch.switch_colors[switch_color_idx]), 0)
        top_rect.set_size(DrumSwitch.button_width, DrumSwitch.top_height)
        lv_depad(top_rect)

        top_rect.align_to(self.group, lv.ALIGN.TOP_MID, 0, 0)
        bottom_rect = lv.obj(self.group)
        bottom_rect.set_size(DrumSwitch.button_width, DrumSwitch.button_height)
        bottom_rect.set_style_radius(0,0)
        bottom_rect.align_to(top_rect, lv.ALIGN.OUT_BOTTOM_MID,0,0)
        bottom_rect.set_style_bg_color(pal_to_lv(DrumSwitch.switch_colors[switch_color_idx]), 0)
        bottom_rect.add_event_cb(self.cb, lv.EVENT.CLICKED, None)
        lv_depad(bottom_rect)

        self.led = lv.led(self.group)
        self.led.set_size(touch_px(5, 8), touch_px(5, 8))
        self.led.align_to(top_rect, lv.ALIGN.CENTER,0,0)
        self.led.set_brightness(150)
        self.led.set_color(pal_to_lv(DrumSwitch.led_on_color))
        self.led.off()
        self.on = False

    def update_sequencer(self):
        """Update the sequencer entry when switch is turned on or off. Also has to be done when row voice changes, because _NOTE_OF_ROW changes."""
        row = app.rows[self.row]
        if(self.on):
            kwargs = {'position': self.col, 'func': amy.send, 'args': [], 'synth': self.synth, 'note': _NOTE_OF_ROW[self.row], 'vel': 1.0}
            if self.sequencer_event is None:
                self.sequencer_event = app.drum_seq.add(**kwargs)
            else:
                self.sequencer_event.update(**kwargs)
            length = int((amy.AMY_SEQUENCER_PPQ/2) * 16) 
            offset = int(amy.AMY_SEQUENCER_PPQ/2) * self.col
        else:
            if self.sequencer_event is not None:
                self.sequencer_event.remove()
            self.sequencer_event = None

    def set(self, val):
        if(val):
            self.on = True
            self.led.on()
        else:
            self.on = False
            self.led.off()
        self.update_sequencer()

    def get(self):
        return self.on

    def cb(self, e):
        if(self.on):
            self.set(False)
        else:
            self.set(True)


def _row_width():
    """How wide a row comes out: preset menu, sixteen steps, three knobs."""
    return ((DrumSwitch.button_width + 12) * 16 + 175 + 100
            + (_DROPDOWN_W - 100) + 3 * (_KNOB_SIZE - 50))


# Left edge of the first beat LED, which has to sit over the middle of the first
# step button. 105 is where that landed with the original sizes.
_LED_STRIP_X = (105 + (_DROPDOWN_W - 100)
                + ((DrumSwitch.button_width + 10) - 40) // 2 - (_LED_SIZE - 10) // 2)


# A row of LEDs to keep time with and some labels
class LEDStrip(UIElement):
    def __init__(self):
        super().__init__() 
        self.leds= []
        if _COMPACT:
            self._init_compact()
            return
        self.group.set_size(_row_width(), DrumSwitch.button_height+65)
        for i in range(16):
            l = lv.led(self.group)
            l.set_size(_LED_SIZE,_LED_SIZE)
            l.set_brightness(150)
            if(i%4==0):
                l.set_color(pal_to_lv(DrumSwitch.led_on_color))
            else:
                l.set_color(pal_to_lv(92))                
            l.off()
            if i==0:
                l.align_to(self.group, lv.ALIGN.LEFT_MID,_LED_STRIP_X,0)
            else:
                # One LED per step button, so they share the button pitch.
                l.align_to(self.leds[i-1], lv.ALIGN.OUT_RIGHT_MID, DrumSwitch.button_width + 10 - _LED_SIZE, 0)
            self.leds.append(l)
        if touch_first():
            # These three headings used to be one label with the gaps typed in
            # as spaces, which only lands over the knobs at one knob size in one
            # font. Give each knob its own.
            step_pitch = DrumSwitch.button_width + 10
            knobs_left = _LED_STRIP_X + _LED_SIZE // 2 - step_pitch // 2 + 16 * step_pitch + _KNOB_GAP
            for i, name in enumerate(("Vol", "Pitch", "Pan")):
                desc = lv.label(self.group)
                desc.set_text(name)
                desc.set_style_text_font(_ROW_FONT, 0)
                desc.set_width(_KNOB_SIZE)
                desc.set_style_text_align(lv.TEXT_ALIGN.CENTER, 0)
                desc.align_to(self.group, lv.ALIGN.LEFT_MID, knobs_left + i * (_KNOB_SIZE + _KNOB_GAP), 0)
        else:
            descs = lv.label(self.group)
            descs.set_text("Vol             Pitch            Pan")
            descs.align_to(self.leds[-1], lv.ALIGN.OUT_RIGHT_MID, 45, 0)
        self.group.remove_flag(lv.obj.FLAG.SCROLLABLE)

    def _init_compact(self):
        # One LED over each step button of the page showing, and the knob
        # names over the knobs on the third page.
        self.group.set_size(tulip.screen_size()[0] - 2 * _C_MARGIN, _C_LED_STRIP_H)
        lv_depad(self.group)
        for i in range(16):
            l = lv.led(self.group)
            l.set_size(_LED_SIZE, _LED_SIZE)
            l.set_brightness(150)
            l.set_color(pal_to_lv(DrumSwitch.led_on_color if i % 4 == 0 else 92))
            l.off()
            x = _C_STEP_X + (i % _C_STEPS) * _C_STEP_PITCH + (DrumSwitch.button_width - _LED_SIZE) // 2
            l.align_to(self.group, lv.ALIGN.LEFT_MID, x, 0)
            self.leds.append(l)
        labels = []
        for i, name in enumerate(("Vol", "Pitch", "Pan")):
            desc = lv.label(self.group)
            desc.set_text(name)
            desc.set_style_text_font(_ROW_FONT, 0)
            desc.set_style_text_color(pal_to_lv(255), 0)
            desc.set_width(_C_KNOB_SIZE + 20)
            desc.set_style_text_align(lv.TEXT_ALIGN.CENTER, 0)
            desc.align_to(self.group, lv.ALIGN.LEFT_MID, _c_knob_x(i) - 10, 0)
            labels.append(desc)
        self.page_objs = [self.leds[:_C_STEPS], self.leds[_C_STEPS:], labels]
        self.group.remove_flag(lv.obj.FLAG.SCROLLABLE)

    def set(self, idx, val):
        if(val):
            self.leds[idx].on()
        else:
            self.leds[idx].off()



# A row of drum switches with a dropdown on the left for tone
# and some knobs on the right for pitch / vol / pan
class DrumRow(UIElement):
    knob_color = 209
    def __init__(self, items, row, synth=None):
        super().__init__()
        self.preset = ''
        self.vel = 0.5
        self.pitch = 0.5
        self.pan = 0.5
        self.row = row
        self.objs = []
        self.items = items
        self.synth = _BASE_SYNTH + self.row if synth is None else synth
        # Droodown on left
        if _COMPACT:
            self.group.set_size(tulip.screen_size()[0] - 2 * _C_MARGIN, _C_ROW_H)
            # Before anything is aligned in it: align_to() works in the content
            # area, which the padding removed below would then move.
            lv_depad(self.group)
        else:
            self.group.set_size(_row_width(), DrumSwitch.button_height+65)
        self.dropdown = lv.dropdown(self.group)
        self.dropdown.set_options("\n".join(items))
        self.dropdown.set_dir(lv.DIR.BOTTOM)
        self.dropdown.add_event_cb(self.dropdown_cb, lv.EVENT.VALUE_CHANGED, None)
        if touch_first():
            # Before the sizing below: a dropdown measures itself against its
            # font, and its list is what you then have to hit with a fingertip.
            self.dropdown.set_style_text_font(_ROW_FONT, 0)
            self.dropdown.set_style_text_font(_ROW_FONT, lv.PART.SELECTED)
        self.dropdown.set_height(_C_DROPDOWN_H if _COMPACT else _DROPDOWN_H)
        self.dropdown.set_width(_C_DROPDOWN_W if _COMPACT else _DROPDOWN_W)
        self.dropdown.align_to(self.group, lv.ALIGN.LEFT_MID,0,0)
        lv_depad(self.dropdown)
        if _COMPACT:
            # Without padding the name sat at the top of the box. The box is
            # narrow, and the arrow covered the end of "Closed Hat" and
            # "Conga Mid" -- the name needs the width more than the arrow does.
            self.dropdown.set_symbol(None)
            pad = (_C_DROPDOWN_H - _ROW_FONT.get_line_height()) // 2
            self.dropdown.set_style_pad_top(pad, 0)
            self.dropdown.set_style_pad_bottom(pad, 0)
            self.dropdown.set_style_pad_left(4, 0)
            self.dropdown.set_style_pad_right(4, 0)
        for i in range(4):
            for j in range(4):
                d = DrumSwitch(switch_color_idx=i, row=row, col = j + i*4, synth=self.synth)
                self.objs.append(d)
                d.group.set_parent(self.group)
                d.group.set_style_bg_color(pal_to_lv(UIScreen.default_bg_color),lv.PART.MAIN)
                dc = len(self.objs)-1
                if _COMPACT:
                    d.group.align_to(self.group, lv.ALIGN.LEFT_MID,
                                     _C_STEP_X + (dc % _C_STEPS) * _C_STEP_PITCH, 0)
                elif(dc==0):
                    d.group.align_to(self.dropdown, lv.ALIGN.OUT_RIGHT_MID,10,0)
                else:
                    d.group.align_to(self.objs[dc-1].group, lv.ALIGN.OUT_RIGHT_MID,0,0)
                d.group.remove_flag(lv.obj.FLAG.SCROLLABLE)
        # volume / vel knob
        self.knobs = []
        for i in range(3):
            k = lv.arc(self.group)
            k.set_size(*((_C_KNOB_SIZE,) * 2 if _COMPACT else (_KNOB_SIZE,) * 2))
            k.set_style_pad_hor(0,lv.PART.KNOB)
            k.set_style_pad_ver(0,lv.PART.KNOB)
            if(i==2): # pan is special color white/red
                k.set_style_bg_color(pal_to_lv(255), lv.PART.KNOB)
                k.set_style_arc_color(pal_to_lv(224), lv.PART.INDICATOR)
            else: # one color
                k.set_style_bg_color(pal_to_lv(DrumRow.knob_color), lv.PART.KNOB)
                k.set_style_arc_color(pal_to_lv(DrumRow.knob_color), lv.PART.INDICATOR)
            if _COMPACT:
                k.align_to(self.group, lv.ALIGN.LEFT_MID, _c_knob_x(i), 0)
            elif(i==0):
                k.align_to(self.objs[-1].group, lv.ALIGN.OUT_RIGHT_MID,_KNOB_GAP,0)
            else:
                k.align_to(self.knobs[i-1], lv.ALIGN.OUT_RIGHT_MID,_KNOB_GAP,0)
            cb = [self.vel_cb, self.pitch_cb, self.pan_cb][i]
            k.add_event_cb(cb, lv.EVENT.VALUE_CHANGED, None)
            self.knobs.append(k)
        if _COMPACT:
            self.page_objs = [[d.group for d in self.objs[:_C_STEPS]],
                              [d.group for d in self.objs[_C_STEPS:]],
                              self.knobs]

        lv_depad(self.group)
        self.group.remove_flag(lv.obj.FLAG.SCROLLABLE)

    def get(self, idx):
        return self.objs[idx].get()

    def set_vel(self, val):
        self.knobs[0].set_value(int(val*100.0))
        self.vel = val
        self.update_synth()

    def get_vel(self):
        return self.knobs[0].get_value()/100.0

    def set_pitch(self, val):
        self.knobs[1].set_value(int(val*100.0))
        self.pitch = val
        self.update_synth()

    def get_pitch(self):
        return self.knobs[1].get_value()/100.0

    def set_pan(self, val):
        self.knobs[2].set_value(int(val*100.0))
        self.pan = val
        self.update_synth()

    def get_pan(self):
        return self.knobs[2].get_value()/100.0

    def get_preset(self):
        #return self.dropdown.get_selected()
        return self.preset

    def set_preset(self, name):
        idx = self.items.index(name)
        self.dropdown.set_selected(idx)
        self.preset = name
        self.update_synth(name)
        self.update_switches()

    def update_synth(self, name=None):
        if name is not None:
            # Potentially new drum voice.
            drumkit_index = drumkit_index_of_name(name)
            amy.send(synth=self.synth, preset=drumkit_index)
            _NOTE_OF_ROW[self.row] = drumkit[drumkit_index][0]
        amy.send(
            synth=self.synth,
            amp=0.001 + self.vel * 2,  # amp_coef of 0 is ignored.
            freq=amy.ZERO_LOGFREQ_IN_HZ * (2 ** (4 * (self.pitch - 0.5))),  # -2..+2 octaves
            pan=self.pan
        )

    def update_switches(self):
        """For each on switch in the row, we have to update the sequencer with the new midi base_note."""
        # The whole pattern lives under one AMY sequencer tag, and AMY can only
        # erase a tag whole -- so each switch's update() re-sends every step.
        # Batching collapses a row's worth of those into one rebuild at the end
        # rather than one per switch.
        with app.drum_seq.batch():
            for switch in self.objs:
                switch.update_sequencer()

    def vel_cb(self, e):
        self.vel = e.get_target_obj().get_value() / 100.0
        self.update_synth()

    def pitch_cb(self, e):
        self.pitch = e.get_target_obj().get_value() / 100.0
        self.update_synth()

    def pan_cb(self, e):
        self.pan = e.get_target_obj().get_value() / 100.0
        self.update_synth()

    def dropdown_cb(self, e):
        name = self.items[e.get_target_obj().get_selected()]
        self.set_preset(name)


# Called from AMY's sequencer, just updates the LEDs
def beat_callback(t):
    global app
    app.current_beat = int((t / 24) % 16)

    app.leds.set((app.current_beat-1)% 16, 0)
    app.leds.set(app.current_beat, 1)

def quit(screen):
    # Clear all the sequenced stuff
    screen.drum_seq.clear()
    screen.led_seq.clear()


def drumkit_index_of_name(name):
    global drumkit
    return [d[1] for d in drumkit].index(name)


_NUM_ROWS = 7

# Header tabs on a compact screen.
_TAB_W = 84
_TAB_H = 44
_PAGES = ("1-8", "9-16", "Mix")


def _place(app, element, y):
    """Put a row at a fixed height. UIScreen.add() would size it to its
    content, which comes out shorter than the row, so the rows overlapped."""
    element.group.set_parent(app.group)
    element.group.set_style_bg_color(pal_to_lv(app.bg_color), lv.PART.MAIN)
    element.group.set_pos(_C_MARGIN, y)


def _add_page_tabs(app):
    bar_h = tulip.task_bar_size()[1] if app.bar is not None else 0
    parent = app.bar if app.bar is not None else app.group
    # After the header's title, before its quit and switch buttons.
    x = 88
    y = (bar_h - _TAB_H) // 2 if app.bar is not None else 0
    app.page_tabs = []
    for i, name in enumerate(_PAGES):
        tab = lv.button(parent)
        tab.set_size(_TAB_W, _TAB_H)
        tab.set_pos(x, y)
        tab.set_style_radius(6, lv.PART.MAIN)
        tab.set_style_shadow_width(0, lv.PART.MAIN)
        label = lv.label(tab)
        label.set_text(name)
        label.set_style_text_font(_ROW_FONT, 0)
        label.set_style_text_color(pal_to_lv(255), 0)
        label.center()
        tab.add_event_cb(lambda e, i=i: _show_page(app, i), lv.EVENT.CLICKED, None)
        app.page_tabs.append(tab)
        x += _TAB_W + 6
    _show_page(app, 0)


def _show_page(app, index):
    for element in [app.leds] + app.rows:
        for i, objs in enumerate(element.page_objs):
            for obj in objs:
                if i == index:
                    obj.remove_flag(LV_FLAG_HIDDEN)
                else:
                    obj.add_flag(LV_FLAG_HIDDEN)
    for i, tab in enumerate(app.page_tabs):
        tab.set_style_bg_color(pal_to_lv(3 if i == index else 36), lv.PART.MAIN)


def run(screen):
    global app 
    global _NOTE_OF_ROW
    app = screen # we can use the screen obj passed in as a general "store stuff here" class, as well as inspect the UI 

    # Drum machine sequencer - plays notes
    app.drum_seq = sequencer.AMYSequence(16, 8)

    app.offset_y = 10
    if _COMPACT:
        app.offset_x = _C_MARGIN
        app.offset_y = 0
    app.set_bg_color(0)
    app.quit_callback = quit
    app.leds = LEDStrip()
    if _COMPACT:
        _place(app, app.leds, 0)
    else:
        app.add(app.leds, direction=lv.ALIGN.OUT_BOTTOM_LEFT, pad_y=0)
    drum_items = [x[1] for x in drumkit]
    _NOTE_OF_ROW = [0] * _NUM_ROWS
    initial_voices = ['Kick', 'Snare', 'Shaker', 'Closed Hat', 'Open Hat', 'Cowbell', 'Low Tom']
    app.rows = []
    for i in range(_NUM_ROWS):
        row = DrumRow(drum_items, row=i)
        app.rows.append(row)
        drumkit_index = drumkit_index_of_name(initial_voices[i])
        _NOTE_OF_ROW[i] = drumkit[drumkit_index][0]  # drumkit entries are (base_note, name, general_midi_note_if_any).
        amy.send(synth=_BASE_SYNTH + i, num_voices=1, patch_string=amy.message(wave=amy.PCM, preset=drumkit_index))
        row.set_preset(initial_voices[i])
        row.set_vel(.5)
        row.set_pan(.5)
        row.set_pitch(.5)
    if _COMPACT:
        for i, row in enumerate(app.rows):
            _place(app, row, _C_LED_STRIP_H + i * _C_ROW_H)
    else:
        app.add(app.rows, direction=lv.ALIGN.OUT_BOTTOM_LEFT)
    # Have some notes present as default.
    for i in range(16):
        app.rows[2].objs[i].set(True)
    if _COMPACT:
        _add_page_tabs(app)

    app.current_beat = int((seq_ticks() / 24) % 16)
    # Graphical update sequencer -- moves the LEDs
    app.led_seq = sequencer.TulipSequence(8, beat_callback)
    app.present()


