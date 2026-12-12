# 字幕の原稿 text/subtitles_ja.txt を点検し、禁則つきで改行を入れて TR5JP\subs.txt を作る
#   python -I tools/build_subs.py <フォント> <原稿> <出力>
# 原稿の形式（UTF-8）:
#   [名前]                  ムービーはファイル名（fmv1 など）、イベント音声は wav 名（xa1_TL_02 など）
#   # EN: 英語              原文（任意。点検と見直し用）
#   開始秒-終了秒=訳文      訳文に手で改行を入れるときは \n。入れなければ自動で 2 行までに折る
import sys, re
from PIL import ImageFont

LIMIT_EM = 21.0  # 1 行の幅の上限（em）。ムービー 600px/26px ≒ 23em、ゲーム中 ≒ 23em に余裕を見た値
NO_START = set('、。，．・：；？！ー―…‥）」』】〉》〕］｝ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ々ゝゞ～〜')
NO_END = set('（「『【〈《〔［｛')
PUNCT = set('、。！？…」』）')
PARTICLE_END = set('はがをにでとへもやかよねなのば')

def kind(c):
    o = ord(c)
    if 0x30A0 <= o <= 0x30FF or c == 'ー': return 'K'   # カタカナ
    if 0x3040 <= o <= 0x309F: return 'H'
    if 0x4E00 <= o <= 0x9FFF or c in '々〆': return 'C'
    if 0xFF10 <= o <= 0xFF19: return 'D'
    if 0xFF21 <= o <= 0xFF5A: return 'L'
    return 'O'

def wrap(text, width):
    """2 行までに折る。折れなければ None"""
    if width(text) <= LIMIT_EM: return [text]
    best = None
    for i in range(1, len(text)):
        a, b = text[i - 1], text[i]
        if b in NO_START or a in NO_END: continue
        ka, kb = kind(a), kind(b)
        if ka == kb and ka in 'KDL': continue           # カタカナ語・数字・英字の途中
        if a == '・' or b == '・': continue
        l1, l2 = text[:i].rstrip('　'), text[i:].lstrip('　')
        w1, w2 = width(l1), width(l2)
        if w1 > LIMIT_EM or w2 > LIMIT_EM: continue
        score = abs(w1 - w2)
        if a in PUNCT or a == '　': score -= 6
        elif ka == 'H' and kb in 'CK' and a in PARTICLE_END: score -= 3
        elif ka == 'H' and kb in 'CK': score -= 1.5
        elif ka == 'C' and kb == 'C': score += 4                   # 漢語の途中
        elif ka == 'H' and kb == 'H': score += 2
        if best is None or score < best[0]: best = (score, [l1, l2])
    return best[1] if best else None

def main():
    fontpath, src, dst = sys.argv[1:4]
    font = ImageFont.truetype(fontpath, 44)
    width = lambda s: sum(font.getlength(c) for c in s) / 44.0
    out, probs, nsets, ncues = [], 0, 0, 0
    cur, last_end = None, 0.0
    for ln, line in enumerate(open(src, encoding='utf-8-sig'), 1):
        line = line.rstrip('\r\n')
        if not line or line.startswith('#'): continue
        m = re.fullmatch(r'\[([A-Za-z0-9_]+)\]', line)
        if m:
            cur, last_end = m.group(1), 0.0
            out.append('[%s]' % cur); nsets += 1
            continue
        m = re.fullmatch(r'(\d+(?:\.\d+)?)-(\d+(?:\.\d+)?)=(.*)', line)
        if not m or cur is None:
            print('%d: 形式が違う: %s' % (ln, line)); probs += 1; continue
        a, b, t = float(m.group(1)), float(m.group(2)), m.group(3).strip()
        if b <= a: print('%d: 終わりが始まりより前' % ln); probs += 1
        if a < last_end - 0.001: print('%d: 前の字幕と重なる（%s %.2f < %.2f）' % (ln, cur, a, last_end)); probs += 1
        last_end = b
        if not t: print('%d: 訳文が空' % ln); probs += 1; continue
        bad = re.findall(r'[\x21-\x7e]', t.replace('\\n', ''))
        if bad: print('%d: 半角の文字 %s: %s' % (ln, ''.join(bad), t)); probs += 1
        t = t.replace(' ', '　')
        lines = []
        for part in t.split('\\n'):
            w = wrap(part, width)
            if w is None: print('%d: 2 行に収まらない: %s' % (ln, part)); probs += 1; w = [part]
            lines += w
        if len(lines) > 2: print('%d: 3 行以上: %s' % (ln, ' / '.join(lines))); probs += 1
        for k, l in enumerate(lines):
            if k == 0 and l.startswith('……'): l = l[2:]   # 前の字幕からの続きを表す「……」は字幕の頭に置いてよい
            if l and l[0] in NO_START: print('%d: 行頭禁則: %s' % (ln, l)); probs += 1
            if l and l[-1] in NO_END: print('%d: 行末禁則: %s' % (ln, l)); probs += 1
        out.append('%.2f-%.2f=%s' % (a, b, '\\n'.join(lines))); ncues += 1
    open(dst, 'w', encoding='utf-8', newline='\r\n').write('\n'.join(out) + '\n')
    print('字幕 %d 本 %d 枚、問題 %d' % (nsets, ncues, probs))
    sys.exit(1 if probs else 0)

if __name__ == '__main__':
    main()
