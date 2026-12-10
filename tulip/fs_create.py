# fs_create.py

from littlefs import lfs
import os
import subprocess
import sys

USAGE = "Usage: python fs_create.py (amyboard,tulip,tab5,corep4x) [flash]"

# distro -> (port directory, esptool chip, ../fs source directory, asset prefix,
#            build directory)
#
# The first four are separate concepts, which only coincide for the two ESP32-S3
# distros. Tab5 is Tulip on ESP32-P4: it ships the same /sys contents and the
# same published asset names as `tulip`, from a different port directory and for
# a different chip. The CoreP4X is the same port built into its own directory
# (idf.py -DMICROPY_BOARD=COREP4X -B build-COREP4X), with a /sys of its own --
# see COREP4X_LEFT_OUT -- so its images are named apart from the Tab5's.
DISTROS = {
    'tulip':    ('esp32s3',  'esp32s3', 'tulip',    'tulip',    'build'),
    'amyboard': ('amyboard', 'esp32s3', 'amyboard', 'amyboard', 'build'),
    'tab5':     ('esp32p4',  'esp32p4', 'tulip',    'tulip',    'build'),
    'corep4x':  ('esp32p4',  'esp32p4', 'tulip',    'corep4x',  'build-COREP4X'),
}

# What the CoreP4X's /sys leaves out: the examples that need the Tab5's
# 1280x720 screen or its camera, which do not work on a 480x480 panel with no
# camera; and the starfall and startrek games, not wanted on this board. A
# folder leaves out everything in it.
COREP4X_LEFT_OUT = ['ex/kanplay', 'ex/loopstudio', 'ex/scope.py', 'ex/pieces',
                    'ex/camera.py', 'ex/solitaire.py', 'ex/spriteedit.py',
                    'ex/rgb565.py', 'ex/starfall.py', 'ex/startrek.py']

if(len(sys.argv)<2 or sys.argv[1] not in DISTROS):
    print(USAGE)
    sys.exit(1)

distro = sys.argv[1]
port_dir, chip, fs_source, prefix, build_dir = DISTROS[distro]

# Ship editable copies of the built-in apps as /sys/ex/my_*.py -- the frozen
# originals are read-only, and the docs point users at these copies to edit.
# They are gitignored (tulip/fs/tulip/ex/my_*), so regenerate them per build.
# Keyed on the /sys source rather than the distro: tab5 ships the same tree.
if(fs_source=='tulip'):
    import shutil
    for app in ('drums', 'juno6', 'voices', 'worldui'):
        shutil.copyfile('shared/py/%s.py' % (app), 'fs/%s/ex/my_%s.py' % (fs_source, app))

os.chdir(port_dir)

idf_path = os.environ["IDF_PATH"]  # get value of IDF_PATH from environment
parttool_dir = os.path.join(idf_path, "components", "partition_table")  # parttool.py lives in $IDF_PATH/components/partition_table

sys.path.append(parttool_dir)  # this enables Python to find parttool module
from parttool import *  # import all names inside parttool module
import gen_esp32part as gen

if(not os.path.exists(build_dir + '/flash_args')):
    print("Run this after a successful build only")
    sys.exit()

SYSTEM_HOME = "../fs/%s" % (fs_source)

# Copy over only these extensions (compared case-insensitively, so .MID
# and .mid both match).
# .z is the IME dictionary (fs/tulip/ime/jdic.z), a deflate stream rather than
# anything readable -- see shared/gen_jdict.py.
# .perf is a performance file (ex/perf.py): the notes of a piece, as text.
good_exts = [".txt", ".png", ".py", ".json", ".obj", ".wav", ".mid", ".z",
             ".perf"]
# And these folders
source_folders = ['app','ex','im']

# Get the partition info from the built partition table
partition_table_file = build_dir + "/partition_table/partition-table.bin"
with open(partition_table_file, 'rb') as f:
    partition_table = gen.PartitionTable.from_binary(f.read())
vfs_partition = partition_table.find_by_name('vfs')
sys_partition = partition_table.find_by_name('system')

def copy_to_lfs(source, dest):
    #print("Copying %s to %s" % (source, dest))
    source_data = open(source, "rb").read()
    fh = lfs.file_open(fs, dest, "wb")
    lfs.file_write(fs, fh, source_data)
    lfs.file_close(fs, fh)

# First make an empty VFS for the user filesystem
cfg = lfs.LFSConfig(block_size=4096, block_count = int(vfs_partition.size / 4096),  disk_version=0x00020000)
fs = lfs.LFSFilesystem()
lfs.format(fs, cfg)
lfs.mount(fs, cfg)
copy_to_lfs('boot.py', 'boot.py')

print("writing VFS .bin file...")
with open("%s/%s-vfs.bin" % (build_dir, prefix),"wb") as fh:
    fh.write(cfg.user_context.buffer)
print("... done.")

cur_dir = os.getcwd()
os.chdir(SYSTEM_HOME)
folders = [x[0][2:] for x in os.walk('.')][1:]

cfg = lfs.LFSConfig(block_size=4096, block_count = int(sys_partition.size / 4096),  disk_version=0x00020000)
fs = lfs.LFSFilesystem()
lfs.format(fs, cfg)
lfs.mount(fs, cfg)

# Tulip CC's /sys is 3 MiB and the tree no longer fits it: ex/startrek.py took
# the image 16 KB past the 768 blocks there. The Tab5 grew its partition to
# 4 MiB instead (esp32p4/partitions-8MiBplus-ota.csv); a 3 MiB board -- Tulip
# CC, or a Tab5 still on the old table -- ships without the game. Keyed on the
# partition size, as amyboard_fs_create.py does for its big samples. The same goes
# for ex/spriteedit.py, which on its own is 4 blocks too many for those 768.
left_out = []
if fs_source == 'tulip' and sys_partition.size < 0x400000:
    left_out = ['ex/startrek.py', 'ex/spriteedit.py']
    print("system partition under 4 MiB: leaving out %s" % ', '.join(left_out))

if distro == 'corep4x':
    left_out += COREP4X_LEFT_OUT
    print("CoreP4X: leaving out %s" % ', '.join(COREP4X_LEFT_OUT))

def is_left_out(path):
    for p in left_out:
        if path == p or path.startswith(p + '/'):
            return True
    return False

def wanted_file(folder, file):
    return (os.path.splitext(file)[1].lower() in good_exts
            and not is_left_out(folder + '/' + file))

def has_wanted_files(folder):
    for file in os.listdir(folder):
        if wanted_file(folder, file):
            return True
    return False

# Only create the folders that end up holding something, plus their parents.
# os.walk() also finds build-host leftovers that sit next to the sources --
# __pycache__ being the one that reached devices, as an empty directory in
# /sys/ex -- and nothing in them matches good_exts, so this prunes them without
# needing a list of names to skip.
wanted = set()
for folder in folders:
    if has_wanted_files(folder):
        parts = folder.split('/')
        for i in range(len(parts)):
            wanted.add('/'.join(parts[:i + 1]))

# os.walk() is top-down, so a parent is always created before its children.
for folder in folders:
    if folder not in wanted:
        continue
    lfs.mkdir(fs,folder)
    for file in os.listdir(folder):
        if wanted_file(folder, file):
            copy_to_lfs(folder+'/'+file, folder+'/'+file)

os.chdir(cur_dir)

print("writing sys .bin file...")
with open("%s/%s-sys.bin" % (build_dir, prefix),"wb") as fh:
    fh.write(cfg.user_context.buffer)
print("... done.")


# Gamma9001 drum banks: generate drums.bin from the amy submodule and flash it
# into the `drums` partition (AMY mmaps it at boot; see amy_connector.c).
drums_partition = None
try:
    drums_partition = partition_table.find_by_name('drums')
except Exception:
    pass
if drums_partition is not None:
    subprocess.check_call([sys.executable, '-m', 'amy.headers', 'gamma9001'], cwd='../../amy')
    drums_bin = open('../../amy/build/drums.bin', 'rb').read()
    if len(drums_bin) > drums_partition.size:
        raise SystemExit("drums.bin (%d bytes) does not fit the drums partition (%d bytes)"
                         % (len(drums_bin), drums_partition.size))
    with open('%s/%s-drums.bin' % (build_dir, prefix), 'wb') as fh:
        fh.write(drums_bin)
    print("drums.bin: %d bytes into %s partition at %s" % (
        len(drums_bin), 'drums', hex(drums_partition.offset)))

# Update the flash_args file to have the sys and user partitions
flash_args = open(build_dir + '/flash_args','r').read().split('\n')[:-1]
flash_args.append('%s %s-sys.bin' % (hex(sys_partition.offset), prefix))
flash_args.append('%s %s-vfs.bin' % (hex(vfs_partition.offset), prefix))
if drums_partition is not None:
    flash_args.append('%s %s-drums.bin' % (hex(drums_partition.offset), prefix))
new_flash_args = open('%s/flash_args_%s' % (build_dir, prefix),'w')
for f in flash_args:
    new_flash_args.write('%s\n' % (f))
new_flash_args.close()
os.chdir(build_dir)
# check_call, not os.system: a failed merge here used to leave a stale
# dist/*-full-*.bin behind and still exit 0, which CI would happily publish.
subprocess.check_call(['esptool.py', '--chip', chip, 'merge_bin',
                       '-o', '%s.bin' % (prefix), '@flash_args_%s' % (prefix)])
os.chdir('..')

# I don't love this but it works
# i wonder if i can get CMake to pass along MICROPY_BOARD to this program in a shell instead
MICROPY_BOARD = subprocess.check_output("grep MICROPY_BOARD " + build_dir + "/CMakeCache.txt | cut -d '=' -f2 | awk '{print $1}'",shell=True)[:-1].decode('ascii')
os.system("mkdir -p dist")
os.system("cp %s/%s.bin dist/%s-full-%s.bin" % (build_dir, prefix, prefix, MICROPY_BOARD))
os.system("cp %s/micropython.bin dist/%s-firmware-%s.bin" % (build_dir, prefix, MICROPY_BOARD))
os.system("cp %s/%s-sys.bin dist/%s-sys.bin" %(build_dir, prefix, prefix))

# Optionally do the flash of the whole image
if(len(sys.argv)>2):
    if(sys.argv[2]== 'flash'):
        print("Writing full image")
        os.system("esptool.py --chip %s write_flash 0x0 dist/%s-full-%s.bin" % (chip, prefix, MICROPY_BOARD))

os.chdir('..')

