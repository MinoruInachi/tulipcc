# m5cardkb.py - driver for CardKB keyboard

# If you import m5cardkb.py, Tulip will take input from the cardKB
# it uses the frame callback to "thread" out the keyboard listener
# this means that a game or etc may take control of the KB until you add it back 
# You can adapt this to read characters without sending them to Tulip

from machine import Pin
import tulip

i2c = tulip.grove_i2c()

# The CardKB sends its arrow keys as single bytes 0xB4-0xB7; Tulip's arrow keys
# are 258-261 (see keyscan.c), so without this they arrived as nothing at all.
_KEYMAP = {0xB4: 260, 0xB5: 259, 0xB6: 258, 0xB7: 261}  # left, up, down, right

# The CardKB has no Ctrl, so Fn stands in for it. Fn and a key sends a code
# of its own, 128-175, numbered along the keyboard's rows (its firmware's
# KeyMap). Like Ctrl, Fn applies to the next key only, unless it is held
# down to lock it. A letter becomes its control code: Fn, C is the
# interrupt, Fn, X saves in the editor, and Fn, Q quits an app. Fn, Tab is
# Ctrl-Tab, which switches apps. Fn, Space is Ctrl-Space, the IME toggle
# (0x1c, as keyscan.c makes a hardware keyboard's); Ctrl-\, the other one,
# cannot be had, since backslash is on Sym. Every other Fn code is dropped:
# they mean nothing here, and sent on they arrived as stray bytes.
for _row, _first in (("qwertyuiop", 141), ("asdfghjkl", 154), ("zxcvbnm", 166)):
    for _i, _ch in enumerate(_row):
        _KEYMAP[_first + _i] = ord(_ch) & 0x1f
_KEYMAP[140] = 263   # Fn, Tab
_KEYMAP[175] = 0x1c  # Fn, Space
_FN_FIRST, _FN_LAST = 128, 175

# Frames left before looking for an unplugged CardKB again. An unplugged one
# makes readfrom() raise OSError, and letting that out of a frame callback
# printed it every frame; checking about twice a second instead also picks the
# keyboard back up when it is plugged in again.
_skip = 0

def cardkb_callback(stuff):
    global _skip
    if _skip:
        _skip -= 1
        return
    try:
        b = i2c.readfrom(0x5f,1)
    except OSError:
        _skip = 30
        return
    if(len(b)):
        if b[0] != 0:
            key = _KEYMAP.get(b[0])
            if key is None:
                if _FN_FIRST <= b[0] <= _FN_LAST:
                    return
                key = b[0]
            tulip.key_send(key)
            
tulip.frame_callback(cardkb_callback)

