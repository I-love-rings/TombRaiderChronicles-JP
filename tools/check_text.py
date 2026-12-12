# 訳文の点検: 書式記号・制御文字の一致、同じ英語に違う訳、手動改行の禁則、未訳の残り
import re, sys
from collections import defaultdict
def rd(p):
    d = {}
    for l in open(p, encoding='utf-8'):
        l = l.rstrip('\n')
        if not l or l.startswith('#'): continue
        k, v = l.split('=', 1); d[k] = v
    return d
en, ja = rd('text/strings_en.txt'), rd('text/strings_ja.txt')
# 英語のまま使う項目（strings_ja.txt には書かない。DLL がゲームの ENGLISH.DAT から補う）
KEEP_EN = {1, 2, 3, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 105, 200, 235, 236, 250, 270, 304, 308}
DEBUG = set(range(1, 4)) | set(range(18, 55)) | {200, 235, 236, 250, 308}
pat = re.compile(r'%[0-9]*[ds]|\\x[0-9A-F]{2}')
no_start = set('、。，．・：；？！ー―…‥）」』】〉》ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ々～')
no_end = set('（「『【〈《')
probs = 0
for k in en:
    if k not in ja:
        if int(k) not in KEEP_EN: print('欠落', k); probs += 1
        continue
    if int(k) in KEEP_EN: print('英語のまま使う項目に訳がある', k); probs += 1
    if pat.findall(en[k]) != pat.findall(ja[k]): print('記号の不一致', k, en[k], ja[k]); probs += 1
    if int(k) not in DEBUG and en[k] == ja[k] and re.search('[A-Za-z]{3}', en[k]) and k not in ('105', '304'):
        print('未訳?', k, en[k]); probs += 1
    for line in ja[k].split('\\n'):
        if line and line[0] in no_start: print('行頭禁則', k, line); probs += 1
        if line and line[-1] in no_end: print('行末禁則', k, line); probs += 1
m = defaultdict(set)
for k in en:
    if k not in ja: continue
    key = re.sub(r'^(\\x[0-9A-F]{2} )+|( \\x[0-9A-F]{2})+$', '', en[k]).strip().lower()
    val = re.sub(r'^(\\x[0-9A-F]{2} )+|( \\x[0-9A-F]{2})+$', '', ja[k]).strip()
    m[key].add(val)
for key, vals in sorted(m.items()):
    if len(vals) > 1: print('訳の揺れ', repr(key), vals)
# 半角・全角の混在（括弧と記号）
for k, v in ja.items():
    if re.search(r'[()!?]', re.sub(r'\\x..', '', v)) and int(k.split(':')[-1], 16 if ':' in k else 10) not in DEBUG:
        print('半角記号', k, v)
print('問題', probs)
