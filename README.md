# Tomb Raider: Chronicles 日本語化パッチ（非公式）

PC 版「Tomb Raider: Chronicles」（GOG 版）の画面の文字を日本語で表示し、ムービーとイベントシーン・会話の音声に日本語字幕を付ける非公式パッチと、そのビルド用のソースです。
メニュー・インベントリ・レベル名・統計・オプション・ボタン設定・スタッフロールの役職名・起動時のセットアップ画面を日本語にし、ムービー 8 本とイベント音声 50 本に字幕（629 枚）を出します。音声は英語のままです。

- 配布物: [Releases](https://github.com/I-love-rings/TombRaiderChronicles-JP/releases) の `TombRaiderChronicles_JP_Patch_v*.zip`
- 利用者向けの説明: [dist_src/README.txt](dist_src/README.txt)（配布 zip の README.txt の元）

## 使い方（要約）

1. ゲームを終了し、zip を展開する
2. `日本語化パッチを適用.bat` を実行する（GOG Galaxy で入れたゲームのフォルダは自動で見つける）
3. ゲームを起動する

元に戻すときは `日本語化パッチを外す.bat`。ゲームの exe とデータは書き換えません（`dinput.dll` と `TR5JP\` を置き、同梱の `ddraw.dll` を DDrawCompat v0.7.2 に入れ替えるだけ）。
設定は `TR5JP\tr5jp.ini`（文字の大きさ・位置、字幕のオン・オフと位置、ジョイスティックの遊び）。

## 訳について

- 画面の文字は英語の ENGLISH.DAT から、字幕は音声を faster-whisper（medium.en）で書き起こした英語から訳しました。他の版の公式日本語訳は使っていません。
- 字幕の英語は機械の書き起こしなので、聞き違いを文脈から直した箇所や、聞き取れない名前を言い換えた・省いた箇所があります。字幕の時刻も書き起こしから決めています。
- このリポジトリには英語の原文とゲームのデータは入っていません。英語のままでよい開発用の項目などは `text/strings_ja.txt` に書かず、DLL がゲームの ENGLISH.DAT から補います。

## フォルダ構成

```
src/tr5jp.c        本体（dinput.dll のプロキシ。日本語の描画・ENGLISH.DAT の差し替え・ジョイスティックの遊び）
src/subs.inc       字幕（イベント音声とムービー）
src/tr5jp.rc       バージョン情報
text/strings_ja.txt    画面の文字の訳（ID=本文、exe:アドレス=本文 は exe 内の文字列）
text/subtitles_ja.txt  字幕の訳（[音声の名前] と 開始秒-終了秒=訳文）
text/tr5jp.ini     設定ファイルの既定値
tools/build.sh     一括ビルド（Git Bash）
tools/build_font.py    BIZ UDPゴシックから日本語のグリフ画像（font.bin）を作る
tools/build_subs.py    字幕を禁則処理つきで 2 行までに折り、点検して TR5JP/subs.txt を作る
tools/check_text.py    画面の文字の訳の点検（書式記号・禁則・訳の揺れ）
tools/extract.py, dump_dat.py  ゲームの ENGLISH.DAT から英語を書き出す（点検用）
tools/make_dist.py     配布物（bat・README・zip）を作る
tools/tr5dis.py    PCTomb5.exe の静的解析用（逆アセンブル・参照検索）
dist_src/          配布 zip の bat と README.txt の元
fonts/OFL_BIZUDPGothic.txt  BIZ UDPゴシックのライセンス
third_party/DDrawCompat/LICENSE.txt  DDrawCompat のライセンス（0BSD）
```

## ビルド

必要なもの: Git Bash、Python 3（Pillow・NumPy）、`python -m pip install ziglang`（C コンパイラ）、pefile・capstone（tr5dis.py を使う場合）。

1. `fonts/BIZUDPGothic-Regular.ttf` を置く（[BIZ UDPGothic](https://github.com/googlefonts/morisawa-biz-ud-gothic)、OFL）
2. ゲームの `ENGLISH.DAT` を `orig/ENGLISH.DAT` に写し、`python -I tools/extract.py` で `text/strings_en.txt` を作る（訳の点検に使う）
3. `sh tools/build.sh` → `build/dinput.dll` と `build/TR5JP/`
4. 配布物を作るときは、[DDrawCompat v0.7.2](https://github.com/narzoul/DDrawCompat/releases/tag/v0.7.2) の `ddraw.dll` を `third_party/DDrawCompat/` に置き、
   `python -I tools/make_dist.py "BIZ UDPゴシック Regular（グリフを画像化して収録）" fonts/OFL_BIZUDPGothic.txt` → `配布用/`

## しくみ
- exe は変更しない。dinput.dll が DllMain で exe を確認し、増分リンクのサンク（E9 rel32）を書き換える:
  PrintString 0x402261 / GetStringLength 0x4028a1 / クレジット用 0x40237e・0x401eba / LoadFile 0x402d7e。
  IAT の SendMessageA（0xef2940）・MessageBoxA（0xef2938）も差し替え。Gallery 画面の英語は push imm32（0x4aff9e ほか）の即値を差し替え。
- 日本語は 2 バイト（0x80〜0xFF、0xA5 除く、127 進のグリフ番号）。ENGLISH.DAT の読み込み時に strings.txt から DAT を組み立てて返す（strings.txt にない ID は、ゲームの ENGLISH.DAT の英語をそのまま使う）。
- 日本語グリフは font.bin（52px セル、1024x1024、4bit 明るさ+4bit 不透明度、LZNT1）から、ゲームのテクスチャと同じ形式のサーフェスを作り、テクスチャ表の末尾（62・63 番）に置く。描画は setXY4 + AddQuadClippedSorted（drawtype 1、クレジットは 3）。
- 字幕（v1.1.0）:
  - イベント音声: S_CDPlay のサンク 0x401bd6（→0x493760、(track, mode)）でトラック番号を知り、名前は 0x5108c0 の wav 名の表（136 件）から引く。
    DrawGameInfo のサンク 0x402cca（→0x439c50、DrawPhaseGame から毎フレーム）の後で、DirectSound バッファ [0x579ffc] が再生中の時間だけ数えて print_common で画面下に描く。[0x510b14]（今のトラック、停止で -1）が変わったら消す。
  - ムービー: binkw32 の IAT（BinkOpen 0xef2a04、BinkCopyToBuffer 0xef29f4）を差し替え。BinkOpen の名前（movie\fmvN.bik）で字幕を選び、BinkCopyToBuffer の後でロック中の面にソフトウェアで描く（時刻は (FrameNum-1)×FrameRateDiv/FrameRate、BINKCOPYALL を付けて跡を残さない）。面の形式は 24/32 ビット・565・555 に対応（白黒だけなので RGB の並びは問わない）。
  - `src/tr5jp.c` を `-DTR5JP_TEST` で exe にすると、ムービー字幕の描画をゲームなしで BMP に書き出せる（`tr5jp_test.exe dat <TR5JP フォルダ\> <出力>` では組み立てた DAT を書き出す）。
- ジョイスティック: ゲームは軸を -1000〜1000 に設定し（EnumObjects のコールバック 0x4a2c80、サンク 0x402e3c）、±8 を超えると押下とみなす（0x4a9336 付近）。DirectInput の遊びも未設定のため、今のコントローラーでは離していても入力され続ける。サンクを差し替え、元の処理の後で DIPROP_DEADZONE（既定 25%、ini の [joystick] deadzone）を軸ごとに設定する。読み取りは 0x4a2d00（lX→0x86ba3c、lY→0x86ba40、ボタン→0x86ba44）。

## ライセンス

- このリポジトリのソースと訳文: MIT（[LICENSE](LICENSE)）
- 配布物に含まれる BIZ UDPゴシックのグリフ画像: SIL Open Font License 1.1（[fonts/OFL_BIZUDPGothic.txt](fonts/OFL_BIZUDPGothic.txt)）
- 配布物に含まれる DDrawCompat: 0BSD（[third_party/DDrawCompat/LICENSE.txt](third_party/DDrawCompat/LICENSE.txt)）
- 「Tomb Raider」はその権利者の商標です。このパッチは非公式のファンメイドで、権利者とは関係ありません。
