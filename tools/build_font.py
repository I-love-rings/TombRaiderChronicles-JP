# 日本語グリフのアトラス（TR5JP\font.bin）を作る
#   python -I tools/build_font.py <フォント> <訳文> <出力> [プレビューpng]
# 形式（リトルエンディアン）:
#   'TR5F' u32 版=1, u32 件数, u32 セル, u32 em, u32 余白, u32 ページ幅, u32 ページ数
#   件数 × {u32 コードポイント, u16 送り幅(px*4, em 基準), u16 予備}   ※コードポイント昇順
#   ページ数 × {u32 圧縮後サイズ, LZNT1 データ}  展開後は ページ幅² バイト（上位4bit 明るさ / 下位4bit 不透明度）
import sys, struct, ctypes, re
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import numpy as np

CELL, EM, MARGIN, PAGE = 52, 44, 4, 1024
COLS = PAGE // CELL
PER_PAGE = COLS * COLS

def chars_from_text(path):
    s = set()
    for line in open(path, encoding='utf-8'):
        if line.startswith('#') or '=' not in line: continue
        v = line.rstrip('\n').split('=', 1)[1]
        v = re.sub(r'\\x[0-9A-Fa-f]{2}|\\[nt\\]', '', v)
        s.update(c for c in v if ord(c) >= 0x80)
    return s

def base_chars():
    s = set()
    s.update(chr(c) for c in range(0x3041, 0x3097))   # ひらがな
    s.update(chr(c) for c in range(0x30A1, 0x30FB))   # カタカナ
    s.update(chr(c) for c in range(0xFF01, 0xFF5F))   # 全角英数記号
    s.update('ー・、。「」『』【】〈〉《》…‥―～〜×÷±○●◎△▲□■◇◆☆★※→←↑↓♪々〆〇')
    return s

def lznt1(data):
    nt = ctypes.windll.ntdll
    ws, fs = ctypes.c_ulong(), ctypes.c_ulong()
    fmt = 0x0002 | 0x0100
    nt.RtlGetCompressionWorkSpaceSize(fmt, ctypes.byref(ws), ctypes.byref(fs))
    work = ctypes.create_string_buffer(ws.value)
    out = ctypes.create_string_buffer(len(data) + 4096)
    size = ctypes.c_ulong()
    st = nt.RtlCompressBuffer(fmt, data, len(data), out, len(out), 4096, ctypes.byref(size), work)
    if st != 0: raise RuntimeError('RtlCompressBuffer %x' % (st & 0xffffffff))
    return out.raw[:size.value]

def main():
    fontpath, textpath, outpath = sys.argv[1:4]
    preview = sys.argv[4] if len(sys.argv) > 4 else None
    font = ImageFont.truetype(fontpath, EM)
    try:
        font.set_variation_by_axes([700])   # 可変フォントなら太字にする
    except Exception:
        pass
    chars = sorted(chars_from_text(textpath) | base_chars())
    # フォントに無い字を除く
    from fontTools.ttLib import TTFont
    tt = TTFont(fontpath, fontNumber=0)
    cmap = tt.getBestCmap()
    missing = [c for c in chars if ord(c) not in cmap]
    if missing: print('フォントに無い字:', ''.join(missing))
    chars = [c for c in chars if ord(c) in cmap]
    asc = round(EM * 0.88)
    npages = (len(chars) + PER_PAGE - 1) // PER_PAGE
    pages = [np.zeros((PAGE, PAGE), np.uint8) for _ in range(npages)]
    prev = [Image.new('RGBA', (PAGE, PAGE), (64, 96, 64, 255)) for _ in range(npages)] if preview else None
    recs = []
    for i, c in enumerate(chars):
        m = Image.new('L', (CELL, CELL), 0)
        ImageDraw.Draw(m).text((MARGIN, MARGIN + asc), c, font=font, fill=255, anchor='ls')
        outline = m.filter(ImageFilter.MaxFilter(5))
        shadow = ImageChops.offset(outline, 2, 2)
        a = np.maximum(np.asarray(m, np.float32),
                       np.maximum(np.asarray(outline, np.float32) * 0.95,
                                  np.asarray(shadow, np.float32) * 0.6))
        lum = np.asarray(m, np.float32)
        # 明るさは不透明度で割った値（縁の半透明部分で暗くならないように）
        with np.errstate(divide='ignore', invalid='ignore'):
            l = np.where(a > 0, lum / a, 0)
        l4 = np.clip(np.rint(l * 15), 0, 15).astype(np.uint8)
        a4 = np.clip(np.rint(a / 255 * 15), 0, 15).astype(np.uint8)
        cell = (l4 << 4) | a4
        p, k = divmod(i, PER_PAGE)
        y, x = divmod(k, COLS)
        pages[p][y*CELL:(y+1)*CELL, x*CELL:(x+1)*CELL] = cell
        if prev:
            rgba = np.zeros((CELL, CELL, 4), np.uint8)
            rgba[..., 0:3] = (l4 * 17)[..., None]
            rgba[..., 3] = a4 * 17
            prev[p].alpha_composite(Image.fromarray(rgba, 'RGBA'), (x*CELL, y*CELL))
        adv = font.getlength(c)
        recs.append(struct.pack('<IHH', ord(c), int(round(adv * 4)), 0))
    with open(outpath, 'wb') as f:
        f.write(b'TR5F' + struct.pack('<7I', 1, len(chars), CELL, EM, MARGIN, PAGE, npages))
        f.write(b''.join(recs))
        for pg in pages:
            z = lznt1(pg.tobytes())
            f.write(struct.pack('<I', len(z))); f.write(z)
    if prev:
        for n, im in enumerate(prev):
            im.save(preview.replace('.png', '%d.png' % n))
    print('字数', len(chars), 'ページ', npages)

if __name__ == '__main__':
    main()
