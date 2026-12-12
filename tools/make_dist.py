# 配布物を作る: 配布用\<名前>\（bat・README・files\）と zip
#   python -I tools/make_dist.py <フォント名> <OFL.txt のパス>
import os, sys, shutil, zipfile
VER = '1.1.0'
NAME = 'TombRaiderChronicles_JP_Patch_v' + VER
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(root)
fontname, ofl = sys.argv[1], sys.argv[2]
out = os.path.join('配布用', NAME)
if os.path.isdir(out): shutil.rmtree(out)
os.makedirs(os.path.join(out, 'files', 'TR5JP'))

def crlf(t): return t.replace('\r\n', '\n').replace('\n', '\r\n')
for src, dst in (('apply.bat.txt', '日本語化パッチを適用.bat'), ('remove.bat.txt', '日本語化パッチを外す.bat')):
    t = open(os.path.join('dist_src', src), encoding='utf-8').read()
    open(os.path.join(out, dst), 'wb').write(crlf(t).encode('cp932'))
t = open('dist_src/README.txt', encoding='utf-8').read().replace('{FONTNAME}', fontname)
open(os.path.join(out, 'README.txt'), 'wb').write(b'\xef\xbb\xbf' + crlf(t).encode('utf-8'))
shutil.copy2('build/dinput.dll', os.path.join(out, 'files', 'dinput.dll'))
shutil.copy2('third_party/DDrawCompat/ddraw.dll', os.path.join(out, 'files', 'ddraw.dll'))  # DDrawCompat v0.7.2 (0BSD)
shutil.copy2('third_party/DDrawCompat/LICENSE.txt', os.path.join(out, 'files', 'TR5JP', 'DDrawCompat_LICENSE.txt'))
for f in ('font.bin', 'strings.txt', 'subs.txt', 'tr5jp.ini'):
    shutil.copy2(os.path.join('build', 'TR5JP', f), os.path.join(out, 'files', 'TR5JP', f))
shutil.copy2(ofl, os.path.join(out, 'files', 'TR5JP', 'OFL.txt'))
zp = os.path.join('配布用', NAME + '.zip')
if os.path.exists(zp): os.remove(zp)
with zipfile.ZipFile(zp, 'w', zipfile.ZIP_DEFLATED) as z:
    for d, _, fs in os.walk(out):
        for f in sorted(fs):
            p = os.path.join(d, f)
            z.write(p, os.path.relpath(p, '配布用'))
for i in zipfile.ZipFile(zp).infolist(): print(i.file_size, i.filename)
print(zp, os.path.getsize(zp))
