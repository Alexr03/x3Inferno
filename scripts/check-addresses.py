# check-addresses.py EXE: checks every address the sources use against the executable on disk.
#   Native {"NAME", 0xRVA, 0xHASH}       the handler at RVA carries the native's hash in its code
#   Site {"name", 0xRVA, COUNT, 0xFNV}   the COUNT bytes at RVA have that FNV-1a 64
# Exits 1 when any fails: a feature cannot be committed with a failing check. The executable is
# only read. `--print` also shows each Site's bytes (to the terminal only).
import glob, os, re, sys
from natives import Exe, fnv

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
exe = Exe([a for a in sys.argv[1:] if not a.startswith('--')][0])
WINDOW = 0x400  # a handler carries its hash within this many bytes
bad = total = 0
for path in sorted(glob.glob(os.path.join(root, '*.cpp')) + glob.glob(os.path.join(root, '*.hpp'))):
    text = open(path, encoding='utf-8').read()
    for name, rva, h in re.findall(r'Native\s+\w+\s*\{\s*"([^"]+)",\s*0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)ULL', text):
        total += 1
        if int(h, 16).to_bytes(8, 'little') not in exe.at(int(rva, 16), WINDOW):
            bad += 1; print('FAIL native %s at %s in %s' % (name, rva, os.path.basename(path)))
    for name, rva, count, h in re.findall(r'Site\s*\w*\s*\{\s*"([^"]+)",\s*0x([0-9A-Fa-f]+),\s*(\d+),\s*0x([0-9A-Fa-f]+)ULL', text):
        total += 1
        got = exe.at(int(rva, 16), int(count))
        if '--print' in sys.argv: print('%s %s: %s' % (name, rva, got.hex(' ')))
        if fnv(got) != int(h, 16):
            bad += 1; print('FAIL site %s at %s in %s: fnv is 0x%016x' % (name, rva, os.path.basename(path), fnv(got)))
print('%d addresses checked, %d failed' % (total, bad))
sys.exit(1 if bad else 0)
