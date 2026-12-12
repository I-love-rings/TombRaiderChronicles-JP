#!/bin/sh
# 日本語化パッチのビルド（Git Bash で実行）: build/ に dinput.dll と TR5JP/ を作る
#   sh tools/build.sh <フォントファイル>
set -e
cd "$(dirname "$0")/.."
FONT="${1:-fonts/BIZUDPGothic-Regular.ttf}"
mkdir -p build/TR5JP
python -I tools/check_text.py
python -I tools/build_subs.py "$FONT" text/subtitles_ja.txt build/TR5JP/subs.txt
# フォントには UI の訳文と字幕の両方の字を入れる
mkdir -p work
cat text/strings_ja.txt build/TR5JP/subs.txt > work/font_chars.txt
python -I tools/build_font.py "$FONT" work/font_chars.txt build/TR5JP/font.bin work/atlas.png
cp text/strings_ja.txt build/TR5JP/strings.txt
cp text/tr5jp.ini build/TR5JP/tr5jp.ini
cd src
python -m ziglang cc -target x86-windows-gnu -O2 -mstackrealign -shared -s \
  -o ../build/dinput.dll tr5jp.c tr5jp.rc -luser32 -lkernel32 -Wall -Wno-unused-function
rm -f ../build/tr5jp.lib
ls -la ../build ../build/TR5JP
