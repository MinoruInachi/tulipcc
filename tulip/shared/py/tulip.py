# tulip.py

# Bring in all c-defined tulip functions
from _tulip import *
from upysh import cd, pwd
import amy
# Imported here, not inside the functions that use it. An `import` statement
# searches the filesystem even for a module that is already loaded, and on an
# ESP a filesystem read is an esp_flash operation that freezes the core it runs
# on for tens of milliseconds -- measured at 34ms for reads and 62ms for writes
# on a Tab5. Nothing on a hot path is left here now that defer() is C on every
# board, but wifi() and upgrade() below still read it out of the module scope.
import time

# The ESP32-P4 boards. They share one port (tulip/esp32p4, the TAB5 sources):
# LVGL drawn over the BG plane, a touch panel instead of a mouse, ESP-Hosted
# Wi-Fi. Test this, not board() == "TAB5", for anything that follows from that
# port; keep board() == "TAB5" for what is really the Tab5's own hardware or its
# 1280x720 screen. Defined ahead of the ui import below, which reads it.
P4_BOARDS = ("TAB5", "COREP4X")

def is_p4():
    return board() in P4_BOARDS

if board() != 'AMYBOARD' and board() != "AMYBOARD_WEB" and board() != "AMYBOARD_VCV":
    from tulip_graphics import *
    from ui import *
    from editor import edit

def sys():
    return root_dir()+"sys/"

# The I2C bus on the Grove socket, which the m5*.py accessory drivers use.
# Everywhere but the P4 boards that is hardware I2C 0. The Tab5 has none to
# spare -- 0 is its keyboard, 1 its internal bus, and machine.I2C() on either
# aborts the chip -- so its Port A (G53 SDA / G54 SCL) is driven with SoftI2C.
# The CoreP4X's internal bus is also I2C 1, held by the C side; its Port A is
# G18 SDA / G16 SCL.
def grove_i2c(freq=400000):
    if board() == 'TAB5':
        from machine import SoftI2C, Pin
        return SoftI2C(scl=Pin(54), sda=Pin(53), freq=freq)
    if board() == 'COREP4X':
        from machine import SoftI2C, Pin
        return SoftI2C(scl=Pin(16), sda=Pin(18), freq=freq)
    from machine import I2C
    return I2C(0, freq=freq)

import midi

# prompt for y/n and return true if Y
def prompt(prompt):
    if board() == "WEB":
        return webnyi()
    print(prompt + " [Yy/Nn]: ", end='')
    r = input()
    if r == 'Y' or r == 'y':
        return True
    return

# Add a string to the users' boot.py -- used by some utlities
# if only_first_create is set, will only write if the file doesn't exist yet
def add_to_bootpy(s, only_first_create=False):
    first = False
    try:
        bootpy = open(root_dir()+"user/boot.py","r").read()
    except OSError:
        first = True
        bootpy = "" # file doesn't exist yet
    
    bootpy = bootpy + "\n" + s + "\n"
    if((only_first_create and first) or (not only_first_create)):
        w = open(root_dir()+'user/boot.py','w')
        w.write(bootpy)
        w.close()

# Save the current state of every AMY synth (0..31) as amy.send_raw() commands
# at the bottom of a file that runs at boot (default: your boot.py), so your
# synth setup comes back on the next boot. Re-saving replaces the previously
# saved block instead of adding another copy.
_SYNTH_STATE_BEGIN = "# -- synth state saved by tulip.save_synth_state() --"
_SYNTH_STATE_END = "# -- end saved synth state --"

def save_synth_state(fn=None):
    if fn is None:
        fn = root_dir() + 'user/boot.py'
    raws = []
    try:
        for synth in range(32):
            for command in amy_get_synth_commands(synth):
                if command:
                    raws.append('i%d%s' % (synth, command))
    except NameError:
        # amy_get_synth_commands is compiled out of modtulip.c on web; Tulip
        # web installs a JS bridge for it at boot, but other web builds don't.
        print("save_synth_state is not available on this build")
        return
    try:
        source = open(fn, 'r').read()
    except OSError:
        source = ""  # file doesn't exist yet
    # Drop any previously saved block so re-saving doesn't stack copies.
    begin = source.find(_SYNTH_STATE_BEGIN)
    if begin != -1:
        end = source.find(_SYNTH_STATE_END, begin)
        tail = source[end + len(_SYNTH_STATE_END):] if end != -1 else ""
        source = source[:begin].rstrip('\n') + '\n' + tail.lstrip('\n')
    if not raws:
        print("No synths are set up, nothing to save.")
        return
    block = [_SYNTH_STATE_BEGIN, "import amy"]
    block += ["amy.send_raw(%r)" % r for r in raws]
    block.append(_SYNTH_STATE_END)
    source = source.rstrip('\n')
    if source:
        source += '\n\n'
    w = open(fn, 'w')
    w.write(source + '\n'.join(block) + '\n')
    w.close()
    print("Saved %d synth commands to %s" % (len(raws), fn))

# Wrapper around AMY tempo to store it
amy_bpm = 108
def seq_bpm(bpm=None):
    global amy_bpm
    if bpm is None:
        return amy_bpm
    else:
        amy.send(tempo=bpm)
        amy_bpm = bpm

def seq_ppq(ppq=None):
    if ppq is not None:
        print("You can no longer set PPQ in Tulip. It's fixed at %d" % (amy.AMY_SEQUENCER_PPQ))
    return amy.AMY_SEQUENCER_PPQ

# MIDI realtime clock sync mode. 0/False (default): internal clock, realtime
# messages neither followed nor sent. 1/True: follow incoming MIDI realtime
# clock/start/stop (F8/FA/FC). 2 (or send=True): Tulip is the clock master and
# sends F8 at 24 PPQ from its own tempo, plus FA/FC on sequencer start/stop.
# Sent as an AMY wire command (external_midi_sync / zC), so it works identically
# on firmware and the web builds, where AMY is a separate WASM module reachable
# only via the wire protocol.
def external_midi_sync(mode=True, send=False):
    if send:
        mode = 2
    amy.send(external_midi_sync=int(mode))

def remap():
    if board() == "WEB":
        return webnyi()
    print("Type key or key combo you wish to remap: ",end='')
    (_, scan, mod) = key_wait()
    print()
    print("Type ASCII (0-127) code for the symbol you want (see https://ascii-codes.com/): ", end='')
    code = int(input())
    cmd = "tulip.key_remap(%d,%d,%d)" % (scan, mod, code)
    key_remap(scan, mod, code)
    if prompt("Remapped. Add \"%s\" to your boot.py?" % (cmd)):
        add_to_bootpy(cmd)
        print("All done. Reboot Tulip!")

def version():
    # Returns current tulip version (aka git hash and compiled date)
    me = build_strings()
    return me[2].replace("-", "") + "-" + me[1].replace("-dirty", "")

def free_disk_bytes():
    import os
    st = os.statvfs('.')
    return st[1] * st[3]

def root_dir():
    try:
        import uos

        root_directory = "/"
        if board() == "DESKTOP":
            # HOME on mac/linux; Windows has no HOME, fall back to USERPROFILE.
            home = uos.getenv("HOME") or uos.getenv("USERPROFILE")
            xdg_data_directory = home + "/.local/share"

            if (exists(xdg_data_directory)):
                root_directory = xdg_data_directory + "/tulipcc/"
            else:
                # fall back to ~/Documents if XDG base directory spec is not supported
                root_directory = home + "/Documents/tulipcc/"
        elif board() == "WEB":
            root_directory = "/tulip4/"
        elif board() == "AMYBOARD_WEB":
            root_directory = "/amyboard/"
        elif board() == "AMYBOARD_VCV":
            # Visible, user-editable location: sketch lives at
            # ~/Documents/AMYboard/user/current/sketch.py
            # (HOME on mac/linux, USERPROFILE on Windows)
            home = uos.getenv("HOME") or uos.getenv("USERPROFILE")
            root_directory = home + "/Documents/AMYboard/"
        return root_directory
    except:
        return "/"

# --- microSD card (Tab5 and CoreP4X) -----------------------------------------
# The Tab5's built-in microSD slot is driven through MicroPython's machine.SDCard
# block device (not the BSP's bsp_sdcard_mount, which pulls in ESP-IDF FATFS and
# clashes with MicroPython's own oofatfs at link time). Pins come from the M5Stack
# BSP: CLK=43, CMD=44, D0-3=39/40/41/42; the card's I/O rail is the P4 on-chip LDO
# channel 4 (ldo=4 is mandatory -- omitting it resets the board). The SDCard object
# is kept in a module global so the GC can't collect it (its __del__ releases the
# LDO and unpowers the card).
#
# The CoreP4X's slot is on GPIO 7/8/10 with CS on 50, and M5 drives it in SPI
# mode: the SDMMC host is ESP-Hosted's, for the Wi-Fi add-on. SPI tops out lower
# than it looks -- at 20 MHz block reads came back as zeros with no error at all,
# so a corrupt read would pass unnoticed. 16 MHz read and wrote 4 MB intact on
# the card tried; 10 MHz is the default for the margin.
_sd_card = None

def sd_mount(path="/sd", width=4, freq=None):
    # Mount the microSD card at `path`. On the Tab5 width=4 (fast) or 1; the
    # CoreP4X's card is in SPI mode and ignores it. Returns the mount path; if
    # already mounted, returns the existing path without remounting.
    global _sd_card
    if board() not in ("TAB5", "COREP4X"):
        raise OSError("sd_mount is Tab5 and CoreP4X only")
    if _sd_card is not None:
        return _sd_card[1]
    import machine, vfs
    if board() == "COREP4X":
        sd = machine.SDCard(slot=2, sck=10, miso=8, mosi=7, cs=50,
                            freq=freq or 10_000_000)
    else:
        if width not in (1, 4):
            raise ValueError("width must be 1 or 4")
        data = (39, 40, 41, 42) if width == 4 else (39,)
        sd = machine.SDCard(slot=0, width=width, sck=43, cmd=44, data=data, ldo=4,
                            freq=freq or 20_000_000)
    try:
        if sd.ioctl(1, 0) != 0:  # card init; -1 usually means no card inserted
            raise OSError("no SD card / init failed")
        vfs.mount(sd, path)
    except Exception:
        sd.deinit()
        raise
    _sd_card = (sd, path)
    return path

def sd_unmount():
    # Unmount the microSD card and release the SDCard (and the Tab5's LDO). Safe to call when
    # nothing is mounted.
    global _sd_card
    if _sd_card is None:
        return
    sd, mp = _sd_card
    _sd_card = None
    import vfs
    try:
        vfs.umount(mp)
    except Exception:
        pass
    sd.deinit()

def sd_mounted():
    # True if the microSD card is currently mounted by sd_mount().
    return _sd_card is not None

def sd_info():
    # Dict of size/geometry for the mounted card, or None if not mounted.
    if _sd_card is None:
        return None
    import os
    sd, mp = _sd_card
    st = os.statvfs(mp)
    sectors = sd.ioctl(4, 0)
    sector_size = sd.ioctl(5, 0)
    return {
        "mount": mp,
        "sectors": sectors,
        "sector_size": sector_size,
        "capacity": sectors * sector_size,
        "total": st[1] * st[2],
        "free": st[1] * st[3],
    }

# This is only (fow now) done from macOS .app packages.
# For linux/windows, it's copied on build -- no predefined packages for those (yet)
# For iOS we work in the app folder, so no need to copy
def desktop_copy_sys(dest):
    import os
    if app_path().endswith(".app"): # running from an app bundle
        print("Copying system folder from app bundle on first run... ")
        tulip_home = app_path()+"/Contents/Resources/tulip_home"
        cmd = "cp -Rf \"%s/\" \"%s\"" % (tulip_home, dest)
        os.system(cmd)


# Where upgrade() looks for firmware: (GitHub repo, rolling release tag) per
# board. Tulip and AMYboard release continuously from shorepine/tulipcc to their
# own rolling tag. TAB5 and COREP4X are fork ports -- not built upstream, so
# each OTAs from the fork's own rolling release (.github/workflows/tab5-release.yml
# and corep4x-release.yml) instead. Boards not listed here use the default.
_RELEASE_REPOS = {
    "AMYBOARD": ("shorepine/tulipcc",    "amyboard"),
    "TAB5":     ("MinoruInachi/tulipcc", "tab5"),
    "COREP4X":  ("MinoruInachi/tulipcc", "corep4x"),
}
_DEFAULT_RELEASE_REPO = ("shorepine/tulipcc", "tulip")

def get_latest_release(pr=None, repo=None, tag=None):
    import json
    from upysh import rm
    # A specific PR's firmware comes from that PR's Vercel preview bundle, not a
    # GitHub release: upgrade(pr=N) lets a pro OTA a PR build. The preview must
    # exist (an open PR that built + bundled firmware); otherwise the download 404s.
    if pr is not None:
        if board() == "AMYBOARD":
            base = 'https://amyboard-pr-%d.vercel.app/firmware' % pr
            return ('%s/amyboard-firmware-AMYBOARD.bin' % base, 'pr-%d' % pr,
                    '%s/amyboard-sys.bin' % base, 'pr-%d' % pr)
        if is_p4():
            # The fork has no Vercel PR previews, so there is nothing to fetch.
            print("upgrade(pr=...) is not available on %s; only the rolling release is published." % board())
            return (None, None, None, None)
        base = 'https://tulip-pr-%d.vercel.app/firmware' % pr
        return ('%s/tulip-firmware-%s.bin' % (base, board()), 'pr-%d' % pr,
                '%s/tulip-sys.bin' % base, 'pr-%d' % pr)
    # AMYboard and Tulip each release continuously from main to their own rolling
    # release tag ('amyboard' / 'tulip'), kept non-latest so they never displace
    # releases/latest (the monthly combined release). Only TULIP4_R11 firmware is
    # published to the 'tulip' release; the developer-only boards (TDECK/N16R8/
    # N32R8) aren't there, so their upgrade() finds nothing and returns None.
    # repo/tag override the board's default source, so a Tab5 can be pointed at
    # another fork's rolling release without reflashing.
    (default_repo, default_tag) = _RELEASE_REPOS.get(board(), _DEFAULT_RELEASE_REPO)
    release_api = 'https://api.github.com/repos/%s/releases/tags/%s' % (
        repo or default_repo, tag or default_tag)
    url_save(release_api,'releases_temp.json')
    j = json.load(open('releases_temp.json','r'))
    rm('releases_temp.json')
    mine = None
    sys = None
    for i in j['assets']:
        if board() == "AMYBOARD":
            if i['name'] == 'amyboard-firmware-AMYBOARD.bin':
                mine = i
            if i['name'] == 'amyboard-sys.bin':
                sys = i
        else:
            if i['name'] == 'tulip-firmware-%s.bin' % (board()):
                mine = i
            if i['name'] == 'tulip-sys.bin':
                sys = i
    if mine and sys:
        return (mine['browser_download_url'], mine['updated_at'], sys['browser_download_url'], sys['updated_at'])
    return (None, None, None, None)

def upgrade(pr=None, repo=None, tag=None):
    # pr=N OTAs to PR #N's firmware (from tulip-pr-<N>/amyboard-pr-<N>.vercel.app);
    # otherwise the rolling release for this board. Pros can test a PR build directly.
    # repo/tag point at a different GitHub release than this board's default.
    import time, sys, os
    import tuliprequests as urequests
    try:
        import esp32, machine
        from esp32 import Partition
    except ImportError:
        print("Upgrading only works on AMYboard or Tulip CC. Visit tulip.computer to download the latest Tulip Desktop or Tulip Web.")
        return

    if ip() is None:
        print("Need to be on wifi.")
        return

    # Ensures we are on a OTA partition
    ota_partition = Partition(esp32.Partition.RUNNING).get_next_update()
    # Firmware built before the partition table grew a 'system' partition has no
    # /sys to write, and find() returns an empty list rather than raising.
    sys_partitions = Partition.find(Partition.TYPE_DATA, label="system")
    if(not sys_partitions):
        print("This build has no 'system' partition, so it can't be upgraded over the air. Reflash over USB.")
        return
    sys_partition = sys_partitions[0]

    if(ota_partition is None or (not ota_partition.info()[4].startswith('ota'))):
        print("You are not using OTA partitions.")
        return
    if((board() == "OTHER") or (board() == "DESKTOP")):
        print("Unidentified board type, can't upgrade.")
        return

    # Checks for a new firmware from Github, asks if you want to upgrade to it
    sec_size = 4096

    (latest_mine_url, latest_mine_date, latest_sys_url, latest_sys_date) = get_latest_release(pr, repo, tag)
    if(latest_mine_url is None):
        print("Could not find firmware and system folder for board %s" % (board()))
        return

    if pr is not None:
        print("Upgrading to PR #%d firmware (from its Vercel preview)." % (pr))
    print("For board: %s" % (board()))
    print("Latest firmware: %s" % (latest_mine_date))
    print("Latest /sys    : %s" % (latest_sys_date))
    print()
    do_firmware = False
    do_system = False

    print("Upgrade firmware?       (Y/[N]) ",end='')
    a = input()
    if(a=='Y' or a=='y'):
        do_firmware=True

    print("Upgrade /sys folder?    (Y/[N]) ",end='')
    a = input()
    if(a=='Y' or a=='y'):
        do_system=True
    
    if(do_system):
        try:
            write_size = sys_partition.info()[3]
            r = urequests.get(latest_sys_url)
            # A board on an older partition table can have a smaller 'system'
            # than the image was built for (the Tab5's grew from 3 to 4 MiB).
            # Writing it anyway would leave /sys cut off part-way, so refuse
            # before the first block goes down.
            length = 0
            for (k, v) in getattr(r, 'headers', {}).items():
                if k.lower() == 'content-length':
                    length = int(v)
            if length > write_size:
                r.close()
                raise ValueError("this /sys image is %d bytes but the system partition "
                                 "is %d; reflash over USB" % (length, write_size))
            print("Flashing /sys folder... ")
            block_c = 0
            for chunk in r.generate(chunk_size=sec_size):
                if len(chunk) < sec_size:
                    print("Last chunk, adding padding of sys folder")
                    chunk = chunk + bytes(b'\xff'*(sec_size - len(chunk)))
                sys_partition.writeblocks(block_c, chunk)
                if(block_c and (block_c % 128 == 0)):
                    print("%d/%d bytes flashed of sys folder" % (block_c*sec_size, write_size))
                block_c = block_c + 1
            r.close()
            print("Write done.")
        except Exception as e:
            sys.print_exception(e)

    if(do_firmware):
        try:
            write_size = ota_partition.info()[3]
            print("Flashing to OTA partition %s " % (ota_partition.info()[4]))
            r = urequests.get(latest_mine_url)
            block_c = 0
            for chunk in r.generate(chunk_size=sec_size):
                if len(chunk) < sec_size:
                    chunk = chunk + bytes(b'\xff'*(sec_size - len(chunk)))
                ota_partition.writeblocks(block_c, chunk)
                if(block_c and (block_c % 128 == 0)):
                    print("%d/%d bytes flashed of firmware" % (block_c*sec_size, write_size))
                block_c = block_c + 1
            print("Write done. Setting boot partition to %s..." % (ota_partition.info()[4]))
            ota_partition.set_boot()
            # Partition.mark_app_valid_cancel_rollback is set in _boot.py. So if Tulip reboots properly, the partition will be marked OK
        except Exception as e:
            sys.print_exception(e)

    if(do_system or do_firmware): 
        print("Rebooting in 5 seconds...")   
        time.sleep(5)
        machine.reset()

# Return Tulip CC r11 or TDECK battery voltage in V
# This is read from a voltage divider on VBAT into an ADC.
# It's not incredibly accurate, but good enough for a "four-bar" battery indicator
# Things should turn off around 3.1V
def battery(n=5):
    if is_p4():
        # Tab5: the INA226 across the 2S pack, not an ADC divider: ~6-8.4V, not ~3-4.2V.
        # CoreP4X: the M5PM1's reading of its single cell, ~3-4.2V.
        return battery_status()['voltage'] or 0
    if(board()=='TULIP4_R11'):
        pin = 3
    elif(board()=='TDECK'):
        pin = 4
    else:
        return 0

    import time
    from machine import Pin, ADC
    pot = ADC(Pin(pin))
    pot.atten(ADC.ATTN_11DB)
    x = 0
    for i in range(n):
        x = x + pot.read_uv()
        time.sleep(0.1)
    x = ((x / (float(n))) * 2.0) / 1000000.0
    return x

def reload(module):
    import sys
    thing = module
    if(type(thing)!=str): # this is a module, convert to a str
        thing = module.__name__
    try:
        del sys.modules[thing]
    except KeyError:
        pass # it's ok
    if(not is_folder(thing)):
        exec('import %s' % (thing))
    else:
        cd()


def is_folder(fn):
    import os
    try:
        if(os.stat(fn)[0]&0x4000):
            return True
    except:
        pass
    return False

def exists(fn):
    import os
    try:
        r = os.stat(fn)
    except OSError:
        return False
    return True


def store_sample(preset, filename, frames=None, chunk_frames=2048):
    """Write an in-memory PCM preset -- an amy.start_sample() recording or a
    load_sample() preset -- to a 16-bit WAV file, at the preset's own channel
    count and sample rate. frames trims the file (start_sample allocates
    max_frames, and stop_sample() doesn't shorten it). Returns frames written.

    Writes chunk_frames at a time straight from AMY's sample RAM; pending
    MicroPython callbacks (sequencer, MIDI) get to run between chunks. Save to
    /sd rather than the internal flash filesystem: flash writes stall the cache
    AMY renders from. Not available on web, where AMY lives in a separate WASM
    module."""
    import struct
    p = amy_pcm_buffer(preset)
    if p is None:
        raise ValueError("preset %d is not an in-memory sample" % preset)
    buf, channels, sr = p[0], p[1], p[2]
    total = len(buf) // channels
    if frames is None or frames > total:
        frames = total
    n = frames * channels
    data_bytes = n * 2
    f = open(filename, "wb")
    try:
        f.write(b"RIFF" + struct.pack("<I", 36 + data_bytes) + b"WAVEfmt " +
                struct.pack("<IHHIIHH", 16, 1, channels, sr, sr * channels * 2, channels * 2, 16) +
                b"data" + struct.pack("<I", data_bytes))
        step = chunk_frames * channels
        for i in range(0, n, step):
            f.write(buf[i:min(i + step, n)])
    finally:
        f.close()
    return frames

def url_save(url, filename, mode="wb", headers={"User-Agent":"TulipCC/4.0"}):
    if(board()=="WEB"):
        import world_web, js
        def next(x):
            r = open(filename, mode)
            r.write(x)
            r.close()
            return "OK"
        return world_web.grab_bytes_direct(url, headers=headers).then(lambda x: next(x))
    else:
        import tuliprequests as urequests
        d = urequests.get(url, headers = headers).save(filename,mode)
        return d

def url_get(url, headers={"User-Agent":"TulipCC/4.0"}):
    if(board()=="WEB"):
        import world_web
        return world_web.grab_bytes_direct(url, headers=headers)
    else:
        import tuliprequests as urequests
        c = urequests.get(url, headers = headers)
        return c


def url_put(url, filename, headers={"User-Agent":"TulipCC/4.0"}):
    if(board()=="WEB"):
        return webnyi()
    import os
    import tuliprequests as urequests
    filesize = os.stat(filename)[6]
    f = open(filename, 'rb')
    put_response = urequests.put(
        url,
        headers={
            "User-Agent": headers['User-Agent'],
            "Tulip-Filename": filename,
            "Content-Type": "application/octet-stream",
        },
        data=f,
    )
    f.close()


def ip():
    try:
        import network
    except ImportError:
        return "127.0.0.1" # we are on local and it's ok
    if hasattr(network, 'WLAN') and hasattr(network, 'STA_IF'):
        sta_if = network.WLAN(network.STA_IF)
        if(sta_if.isconnected()):
            return sta_if.ifconfig()[0]
    # Wired, on a board that has it (see ethernet()): set_time(), url_get() and
    # the rest only ask whether there is an address, not which link it is on.
    if _eth is not None and _eth.isconnected():
        return _eth.ifconfig()[0]
    return None

# --- Wired Ethernet (CoreP4X only) ---------------------------------------------
# The CoreP4X has an IP101G PHY on the P4's RMII MAC. Its data pins are not
# ESP-IDF's defaults for the P4, so network.LAN() needs every one of them named;
# these are M5's (m5_corep4_pinmap.h), with the PHY at MDIO address 1 and its
# 50 MHz reference clock coming in on GPIO 32. network.LAN() is a singleton, so
# calling this again just waits on the same interface.
_eth = None

def ethernet(wait_timeout=10):
    # Bring up the CoreP4X's Ethernet port and wait for DHCP. Returns the IP
    # address, or None if no link or address arrived within wait_timeout seconds.
    global _eth
    if board() != "COREP4X":
        raise OSError("ethernet is CoreP4X only")
    import network, time
    from machine import Pin
    if _eth is None:
        _eth = network.LAN(mdc=Pin(31), mdio=Pin(36), reset=Pin(52),
                           phy_type=network.PHY_IP101, phy_addr=1, clk_in=Pin(32),
                           crs_dv=Pin(28), rxd0=Pin(29), rxd1=Pin(30),
                           tx_en=Pin(33), txd0=Pin(41), txd1=Pin(35))
    _eth.active(True)
    deadline = time.ticks_add(time.ticks_ms(), int(wait_timeout * 1000))
    while (not _eth.isconnected()) and time.ticks_diff(deadline, time.ticks_ms()) > 0:
        time.sleep_ms(50)
    return _eth.ifconfig()[0] if _eth.isconnected() else None

def set_time():
    import ntptime
    if(ip() is None):
        print("Need to be on wifi")
        return
    ntptime.settime()


def wifi(ssid, passwd, wait_timeout=10, country=None):
    import network, time, _tulip
    if (not hasattr(network, 'WLAN')) or (not hasattr(network, 'STA_IF')):
        print("wifi is not available on this build")
        return None
    sta_if = network.WLAN(network.STA_IF)
    sta_if.active(True)
    if country is not None:
        # network.country() is not the call that does this on an ESP32: it only
        # stores two bytes that the cyw43 (Pico W) driver reads, and nothing in
        # the ESP-IDF path ever looks at them. The regulatory domain there goes
        # through esp_wifi_set_country_code(), which is what _tulip.wifi_country()
        # wraps -- and the default "01" (world safe mode) is what keeps channels
        # 12-14 closed, so a JP AP parked up there is invisible until this runs.
        # It has to come after active(True) started the driver and before
        # connect(), or the scan never reaches those channels.
        if hasattr(_tulip, 'wifi_country'):
            _tulip.wifi_country(country)
        elif hasattr(network, 'country'):
            network.country(country)
    if is_p4():
        if sta_if.isconnected() and sta_if.config('ssid') == ssid:
            return sta_if.ifconfig()[0]
        # ESP-Hosted may auto-connect using its saved config when STA starts.
        # Stop that attempt before applying the explicitly requested config.
        try:
            sta_if.disconnect()
        except OSError:
            pass
    sta_if.connect(ssid, passwd)
    # Association is a few seconds and lands at no particular moment, so a 1s
    # poll used to round the wait up by half a second on average, and by nearly
    # a full second whenever the AP answered just after a tick.
    deadline = time.ticks_add(time.ticks_ms(), int(wait_timeout * 1000))
    while (not sta_if.isconnected()) and time.ticks_diff(deadline, time.ticks_ms()) > 0:
        time.sleep_ms(50)
    return ip()


def tar_create(directory):
    import utarfile
    t = utarfile.TarFile(directory+".tar", 'w')
    t.add(directory)
    t.close()

def tar_extract(file_name, show_progress=True):
    import os
    import utarfile
    tar = utarfile.TarFile(file_name, 'r')
    if(show_progress): print("extracting", file_name)
    for i in tar:
        if i.type == utarfile.DIRTYPE:
            if i.name != './':
                try:
                    os.mkdir(i.name.strip('/'))
                except OSError as error:
                    if(show_progress): print("Warning: directory",i.name,"already exists")
            if(show_progress): print("making:", i.name)
        else:
            if i.name.startswith(".") or "._" in i.name:
                if(show_progress): print("ignoring", i.name)
            else:
                if(show_progress): print("extracting:", i.name)
                sub_file = tar.extractfile(i)
                try:
                    with open(i.name, "wb") as dest:
                        while True:
                            data = sub_file.read(4096)
                            if not data:
                                break
                            dest.write(data)
                except OSError as error:
                    if(show_progress): print("borked on:", i.name)
