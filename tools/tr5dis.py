"""PCTomb5.exe static analysis helper (never runs the exe).
usage:
  python -I tools/dis.py refs 0x507ab8 [range]   # find code referencing a VA (imm/disp, +-range)
  python -I tools/dis.py calls 0x4xxxxx          # find call/jmp rel32 to VA
  python -I tools/dis.py dis 0x4xxxxx [n]        # disassemble n instructions
  python -I tools/dis.py func 0x4xxxxx           # disassemble until ret/int3 padding
"""
import sys, struct, os
import pefile, capstone

HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, '..', 'orig', 'PCTomb5.exe')
pe = pefile.PE(EXE, fast_load=True)
data = open(EXE, 'rb').read()
BASE = pe.OPTIONAL_HEADER.ImageBase
text = pe.sections[0]
TSTART = BASE + text.VirtualAddress
TBYTES = data[text.PointerToRawData:text.PointerToRawData + text.SizeOfRawData]
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = False


def va2off(va):
    return pe.get_offset_from_rva(va - BASE)


def read(va, n):
    o = va2off(va)
    return data[o:o + n]


def dis(va, n=40):
    o = va - TSTART
    out = []
    for ins in md.disasm(TBYTES[o:o + n * 16], va):
        out.append(ins)
        if len(out) >= n:
            break
    return out


def func(va, maxn=3000):
    o = va - TSTART
    out = []
    for ins in md.disasm(TBYTES[o:o + 0x4000], va):
        out.append(ins)
        if ins.mnemonic == 'ret' or len(out) >= maxn:
            # continue if next bytes are not padding and a jump targets beyond
            nxt = ins.address + ins.size
            tgt = max([int(i.op_str, 16) for i in out if i.mnemonic.startswith('j') and i.op_str.startswith('0x')] + [0])
            if tgt < nxt or len(out) >= maxn:
                break
    return out


def refs(target, rng=0):
    res = []
    for k in range(len(TBYTES) - 4):
        v = struct.unpack_from('<I', TBYTES, k)[0]
        if target - rng <= v <= target + rng:
            res.append((TSTART + k, v))
    return res


def calls(target):
    res = []
    for k in range(len(TBYTES) - 5):
        if TBYTES[k] in (0xE8, 0xE9):
            rel = struct.unpack_from('<i', TBYTES, k + 1)[0]
            if TSTART + k + 5 + rel == target:
                res.append(TSTART + k)
    return res


def fstart(va):
    """guess function start: scan back for padding / ret."""
    k = va - TSTART
    while k > 0:
        if TBYTES[k - 1] in (0xCC, 0x90) and TBYTES[k] not in (0xCC, 0x90):
            return TSTART + k
        if TBYTES[k - 1] == 0xC3 and TBYTES[k] not in (0xCC, 0x90):
            return TSTART + k
        k -= 1
    return None


def pr(inss):
    for i in inss:
        print('%08x  %-8s %s' % (i.address, i.mnemonic, i.op_str))


if __name__ == '__main__':
    cmd = sys.argv[1]
    a = int(sys.argv[2], 16)
    if cmd == 'refs':
        rng = int(sys.argv[3], 0) if len(sys.argv) > 3 else 0
        for at, v in refs(a, rng):
            print('%08x -> %08x  (func~%08x)' % (at, v, fstart(at) or 0))
    elif cmd == 'calls':
        for at in calls(a):
            print('%08x  (func~%08x)' % (at, fstart(at) or 0))
    elif cmd == 'dis':
        pr(dis(a, int(sys.argv[3]) if len(sys.argv) > 3 else 40))
    elif cmd == 'func':
        pr(func(a))
