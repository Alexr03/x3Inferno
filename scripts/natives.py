# natives.py NATIVES_JSON EXE NAME...: prints a `Native` line for addresses.hpp for each named native
# (VISE's profiles/natives.1.0.2.1.json has the names; a name may be a regular expression), with
# the whole instructions at the handler's start and their hash, for use as a detour `Site`.
# Needs capstone. The executable is only read.
import json, re, sys, struct, mmap, capstone

def fnv(b):
    h = 0xcbf29ce484222325
    for x in b: h = ((h ^ x) * 0x100000001b3) & (2**64 - 1)
    return h

class Exe:
    def __init__(self, path):
        f = open(path, 'rb'); self.m = m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        pe = struct.unpack_from('<I', m, 0x3c)[0]; n = struct.unpack_from('<H', m, pe + 6)[0]; opt = struct.unpack_from('<H', m, pe + 20)[0]
        self.secs = [struct.unpack_from('<8sIIII', m, pe + 24 + opt + 40 * i) for i in range(n)]
    def at(self, rva, count):
        for _, vs, a, rs, rp in self.secs:
            if a <= rva < a + rs: return self.m[rp + rva - a: rp + rva - a + count]
        raise SystemExit('rva %x is in no section' % rva)

if __name__ == '__main__':
    natives = json.load(open(sys.argv[1]))['natives']; exe = Exe(sys.argv[2])
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    for want in sys.argv[3:]:
        for n in natives:
            if not re.fullmatch(want, n['name']): continue
            rva = int(n['rva'], 16); stolen = 0
            for i in md.disasm(exe.at(rva, 32), rva):
                if stolen >= 5: break
                stolen += i.size
            var = 'n_' + n['name'].split('::')[1].lstrip('_').lower()
            print('inline Native %s{"%s", 0x%08X, 0x%sULL}; // Site {"%s", 0x%08X, %d, 0x%016xULL}' % (
                var, n['name'], rva, n['hash'][2:], n['name'], rva, stolen, fnv(exe.at(rva, stolen))))
