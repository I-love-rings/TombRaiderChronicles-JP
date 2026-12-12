# ENGLISH.DAT の文字列を ID=本文 形式で書き出す
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
from dump_dat import load

def esc(b):
    out = []
    for c in b:
        if c == 0x5c: out.append('\\\\')
        elif c == 0x0a: out.append('\\n')
        elif c == 0x09: out.append('\\t')
        elif c < 0x20 or c >= 0x7f: out.append('\\x%02X' % c)
        else: out.append(chr(c))
    return ''.join(out)

if __name__ == '__main__':
    src = sys.argv[1] if len(sys.argv) > 1 else 'orig/ENGLISH.DAT'
    dst = sys.argv[2] if len(sys.argv) > 2 else 'text/strings_en.txt'
    hdr, strs, _ = load(src)
    with open(dst, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Tomb Raider: Chronicles ENGLISH.DAT 文字列（%d 件）\n' % len(strs))
        for i, s in enumerate(strs):
            f.write('%d=%s\n' % (i, esc(s)))
    print(hdr, len(strs))
