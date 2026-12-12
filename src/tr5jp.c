/*
 * Tomb Raider: Chronicles（GOG 版 PCTomb5.exe 2000-11-13 ビルド）日本語化 DLL
 *
 * dinput.dll のプロキシとして読み込まれ、次を行う。
 *   - ENGLISH.DAT の読み込みを横取りし、TR5JP\strings.txt から作った日本語の DAT を返す
 *   - 文字列描画（PrintString / GetStringLength とクレジット用の同等品）を置き換え、
 *     日本語（2 バイトのグリフ番号）を TR5JP\font.bin のテクスチャで描く。禁則処理つき自動改行
 *   - セットアップ画面（Win32 ダイアログ）に渡す文字列を UTF-16 に直して表示する
 *   - ムービーとイベント音声に日本語字幕を出す（TR5JP\subs.txt、subs.inc）
 * exe が想定と違う場合は何もしない（英語のまま動く）。
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>

/* ---------------------------------------------------------------- 本物の dinput.dll */

static HMODULE g_real;
static FARPROC g_realfn[7];
static const char *const g_names[7] = {
    "DirectInputCreateA", "DirectInputCreateEx", "DirectInputCreateW", "DllCanUnloadNow",
    "DllGetClassObject", "DllRegisterServer", "DllUnregisterServer"};

__attribute__((used)) void *__cdecl di_resolve(int idx)
{
    if (!g_realfn[idx]) {
        if (!g_real) {
            WCHAR path[MAX_PATH];
            UINT n = GetSystemDirectoryW(path, MAX_PATH - 16);
            lstrcpyW(path + n, L"\\dinput.dll");
            g_real = LoadLibraryW(path);
        }
        if (g_real) g_realfn[idx] = GetProcAddress(g_real, g_names[idx]);
    }
    /* 見つからないときは E_FAIL を返す（DirectInputCreate* と Dll* はすべて stdcall なので引数は呼び出し側が積んだまま） */
    return g_realfn[idx] ? (void *)g_realfn[idx] : NULL;
}

/* 呼び出し時の引数をそのまま本物へ渡す。解決できなければ E_FAIL を返す（引数の個数分 ret する） */
#define PROXY(name, idx, argbytes)                                                     \
    __attribute__((naked)) __declspec(dllexport) void name(void)                       \
    {                                                                                  \
        __asm__ volatile("pushl $" #idx "\n\t"                                         \
                         "call _di_resolve\n\t"                                        \
                         "addl $4, %esp\n\t"                                           \
                         "testl %eax, %eax\n\t"                                        \
                         "jz 1f\n\t"                                                   \
                         "jmp *%eax\n"                                                 \
                         "1:\n\t"                                                      \
                         "movl $0x80004005, %eax\n\t"                                  \
                         "ret $" #argbytes "\n\t");                                    \
    }

PROXY(DirectInputCreateA, 0, 16)
PROXY(DirectInputCreateEx, 1, 20)
PROXY(DirectInputCreateW, 2, 16)
PROXY(DllCanUnloadNow, 3, 0)
PROXY(DllGetClassObject, 4, 12)
PROXY(DllRegisterServer, 5, 0)
PROXY(DllUnregisterServer, 6, 0)

/* ---------------------------------------------------------------- ゲーム側のアドレス */

#pragma pack(push, 1)
typedef struct {
    float u, v;
    short w, h, YOffset;
    signed char TopShade, BottomShade;
} CHARDEF;
typedef struct {
    uint16_t drawtype, tpage, flag;
    float u1, v1, u2, v2, u3, v3, u4, v4;
} TEXTURESTRUCT;
#pragma pack(pop)

#define CHARDEFS ((CHARDEF *)0x507ab8)
#define WINXMIN (*(volatile short *)0x55d234)
#define WINYMIN (*(volatile short *)0x55d1e8)
#define WINXMAX (*(volatile short *)0x55d218)
#define WINYMAX (*(volatile short *)0x55d240)
#define SCALEFLAG (*(volatile unsigned char *)0xe4ea60)
#define FRAMECOUNTER (*(volatile int *)0xe4b0fc)
#define FONTSHADES ((volatile uint32_t *)0xe4e560) /* [(col*16+shade)*2] = color, +1 = specular */
#define F_MZNEAR (*(volatile float *)0x51d158)
#define CREDIT_ZADD (*(volatile float *)0x501024)
#define CLIPFLAGS (*(void *volatile *)0xd9ab34)
#define NPOLYTYPE (*(volatile int *)0xe4b100)
#define NTEXTURES (*(volatile int *)0xd9a868)
#define TEXTABLE ((uint8_t *)0xd99da8) /* 43 バイト × 64 */
#define TEXENT 43
#define TEXMAX 64
#define LPDD (*(void *volatile *)0xd9ab91)
#define LPD3DDEV (*(void *volatile *)0xd9ab99)
#define HWFLAGS (*(volatile uint8_t *)0xd9abdd)
#define IID_D3DTEX2 ((const IID *)0x502930)

typedef void(__cdecl *setXY4_t)(void *, int, int, int, int, int, int, int, int, int, void *);
typedef void(__cdecl *addquad_t)(void *, int, int, int, int, void *, int);
typedef void(__cdecl *drawchar_t)(int, int, int, CHARDEF *);
typedef void(__cdecl *drawchars_t)(int, int, int, CHARDEF *, int);
typedef int(__cdecl *loadfile_t)(const char *, void **);
typedef void *(__cdecl *malloc_t)(size_t);
typedef int(__cdecl *dxcreatesurf_t)(void *, void *, void **);

#define SETXY4 ((setXY4_t)0x4c05b0)
#define ADDQUAD ((addquad_t)0x4bc7f0)
#define ADDQUAD_CREDITS (*(addquad_t volatile *)0x876c04)
#define DRAWCHAR ((drawchar_t)0x4805d0)
#define DRAWCHAR_S ((drawchars_t)0x491fe0)
#define LOADFILE ((loadfile_t)0x4a3e10)
#define GAME_MALLOC ((malloc_t)0x4e2220)
#define DXCREATESURF ((dxcreatesurf_t)0x401d2f)

/* 増分リンクのサンク（E9 rel32）と、その本来の飛び先 */
#define TH_PRINTSTRING 0x402261
#define TH_GETSTRLEN 0x4028a1
#define TH_PRINTSTRING_C 0x40237e
#define TH_GETSTRLEN_C 0x401eba
#define TH_LOADFILE 0x402d7e
#define IAT_SENDMESSAGEA 0xef2940
#define IAT_MESSAGEBOXA 0xef2938

/* ---------------------------------------------------------------- 共通 */

static WCHAR g_dir[MAX_PATH]; /* TR5JP\ のフルパス（末尾 \ つき） */

static void jlog(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = wvsprintfA(buf, fmt, ap);
    va_end(ap);
    WCHAR path[MAX_PATH];
    lstrcpyW(path, g_dir);
    lstrcatW(path, L"tr5jp.log");
    HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD wr;
    WriteFile(h, buf, n, &wr, NULL);
    WriteFile(h, "\r\n", 2, &wr, NULL);
    CloseHandle(h);
}

static void *read_file(const WCHAR *name, DWORD *size)
{
    WCHAR path[MAX_PATH];
    lstrcpyW(path, g_dir);
    lstrcatW(path, name);
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFileSize(h, NULL), rd = 0;
    void *p = HeapAlloc(GetProcessHeap(), 0, n + 1);
    if (p && (!ReadFile(h, p, n, &rd, NULL) || rd != n)) {
        HeapFree(GetProcessHeap(), 0, p);
        p = NULL;
    }
    CloseHandle(h);
    if (p) {
        ((char *)p)[n] = 0;
        *size = n;
    }
    return p;
}

static int patch_bytes(uintptr_t addr, const void *src, size_t n)
{
    DWORD old;
    if (!VirtualProtect((void *)addr, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy((void *)addr, src, n);
    VirtualProtect((void *)addr, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)addr, n);
    return 1;
}

static uintptr_t thunk_target(uintptr_t th)
{
    const uint8_t *p = (const uint8_t *)th;
    if (p[0] != 0xE9) return 0;
    return th + 5 + *(const int32_t *)(p + 1);
}

static int set_thunk(uintptr_t th, void *fn)
{
    uint8_t b[5];
    b[0] = 0xE9;
    *(int32_t *)(b + 1) = (int32_t)((uintptr_t)fn - (th + 5));
    return patch_bytes(th, b, 5);
}

/* ---------------------------------------------------------------- フォント */

#define FONT_MAXPAGES 8
typedef struct {
    uint32_t cp;
    uint16_t adv4, pad;
} GLYPHREC;

static int g_font_ok;
static uint32_t g_nglyph, g_cell, g_em, g_margin, g_page, g_npages, g_cols;
static const GLYPHREC *g_glyphs;
static uint8_t *g_pix[FONT_MAXPAGES]; /* 展開済み（上位 4bit 明るさ / 下位 4bit 不透明度） */

/* 設定（TR5JP\tr5jp.ini） */
static int cfg_size10 = 130;   /* 文字の大きさ（縦 240 を基準とした単位 × 10） */
static int cfg_base10 = 10;    /* ベースラインの位置（同上、y からの下方向） */
static int cfg_space10 = 0;    /* 字間（横 640 を基準とした px × 10） */
static int cfg_shade_top = 1, cfg_shade_bottom = 13;
static int cfg_small_pct = 80; /* FF_SMALL のときの縮小率 */
static int cfg_wrap = 1;

typedef LONG(NTAPI *RtlDecompressBuffer_t)(USHORT, PUCHAR, ULONG, PUCHAR, ULONG, PULONG);

static int load_font(void)
{
    DWORD size;
    uint8_t *f = read_file(L"font.bin", &size);
    if (!f) {
        jlog("font.bin を開けません");
        return 0;
    }
    const uint32_t *h = (const uint32_t *)f;
    if (size < 32 || memcmp(f, "TR5F", 4) || h[1] != 1) {
        jlog("font.bin の形式が違います");
        return 0;
    }
    g_nglyph = h[2];
    g_cell = h[3];
    g_em = h[4];
    g_margin = h[5];
    g_page = h[6];
    g_npages = h[7];
    if (g_npages > FONT_MAXPAGES || g_page > 2048 || !g_cell || g_page < g_cell) return 0;
    g_cols = g_page / g_cell;
    g_glyphs = (const GLYPHREC *)(f + 32);
    size_t off = 32 + (size_t)g_nglyph * 8;
    RtlDecompressBuffer_t dec =
        (RtlDecompressBuffer_t)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlDecompressBuffer");
    if (!dec) return 0;
    for (uint32_t p = 0; p < g_npages; p++) {
        if (off + 4 > size) return 0;
        uint32_t zs = *(const uint32_t *)(f + off);
        off += 4;
        if (off + zs > size) return 0;
        uint32_t raw = g_page * g_page;
        g_pix[p] = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, raw);
        ULONG got = 0;
        if (!g_pix[p] || dec(2, g_pix[p], raw, f + off, zs, &got) != 0) {
            jlog("font.bin の展開に失敗しました（ページ %u）", p);
            return 0;
        }
        off += zs;
    }
    return 1;
}

static int glyph_of(uint32_t cp)
{
    int lo = 0, hi = (int)g_nglyph - 1;
    while (lo <= hi) {
        int m = (lo + hi) >> 1;
        if (g_glyphs[m].cp == cp) return m;
        if (g_glyphs[m].cp < cp) lo = m + 1;
        else hi = m - 1;
    }
    return -1;
}

/* グリフ番号 ⇔ 2 バイト。どちらのバイトも 0x80〜0xFF（0xA5 は使わない） */
static uint8_t enc_byte(int k) { return (uint8_t)(k < 0x25 ? 0x80 + k : 0x81 + k); }
static int dec_byte(uint8_t b) { return b < 0xA5 ? b - 0x80 : b - 0x81; }
static int is_jp(const uint8_t *s) { return s[0] >= 0x80 && s[0] != 0xA5 && s[1] >= 0x80 && s[1] != 0xA5; }
static int jp_glyph(const uint8_t *s)
{
    int g = dec_byte(s[0]) * 127 + dec_byte(s[1]);
    return (g < (int)g_nglyph) ? g : -1;
}

/* ---------------------------------------------------------------- 日本語テクスチャ */

static int g_tex_ok;
static void *g_tex_dd, *g_tex_dev;
static void *g_surf[FONT_MAXPAGES], *g_d3dtex[FONT_MAXPAGES];

#define VT(obj, idx) ((*(void ***)(obj))[idx])
typedef HRESULT(WINAPI *qi_t)(void *, const IID *, void **);
typedef ULONG(WINAPI *release_t)(void *);
typedef HRESULT(WINAPI *getdesc_t)(void *, void *);
typedef HRESULT(WINAPI *lock_t)(void *, RECT *, void *, DWORD, HANDLE);
typedef HRESULT(WINAPI *unlock_t)(void *, RECT *);
typedef HRESULT(WINAPI *islost_t)(void *);
typedef HRESULT(WINAPI *restore_t)(void *);

static int fill_surface(void *surf, int page)
{
    uint8_t desc[0x7c];
    memset(desc, 0, sizeof desc);
    *(DWORD *)desc = 0x7c;
    if (((lock_t)VT(surf, 25))(surf, NULL, desc, 0x801 /* WAIT|NOSYSLOCK */, NULL) != 0) return 0;
    LONG pitch = *(LONG *)(desc + 0x10);
    uint8_t *bits = *(uint8_t **)(desc + 0x24);
    const uint32_t *pf = (const uint32_t *)(desc + 0x48);
    uint32_t bpp = pf[3], mask[4] = {pf[4], pf[5], pf[6], (pf[1] & 1) ? pf[7] : 0};
    int sh[4], nb[4];
    for (int c = 0; c < 4; c++) {
        uint32_t m = mask[c];
        sh[c] = 0;
        nb[c] = 0;
        if (!m) continue;
        while (!(m & 1)) {
            m >>= 1;
            sh[c]++;
        }
        while (m & 1) {
            m >>= 1;
            nb[c]++;
        }
    }
    const uint8_t *src = g_pix[page];
    for (uint32_t y = 0; y < g_page; y++) {
        uint8_t *row = bits + (size_t)y * pitch;
        for (uint32_t x = 0; x < g_page; x++) {
            uint8_t s = src[y * g_page + x];
            uint32_t l = (s >> 4) * 17, a = (s & 15) * 17, v = 0;
            uint32_t ch[4] = {l, l, l, a};
            for (int c = 0; c < 4; c++)
                if (nb[c]) v |= (ch[c] >> (8 - (nb[c] > 8 ? 8 : nb[c]))) << sh[c];
            if (bpp == 32) ((uint32_t *)row)[x] = v;
            else if (bpp == 16) ((uint16_t *)row)[x] = (uint16_t)v;
        }
    }
    ((unlock_t)VT(surf, 32))(surf, NULL);
    return 1;
}

static int slot_of(int page) { return TEXMAX - (int)g_npages + page; }

static void put_table(void)
{
    for (uint32_t p = 0; p < g_npages; p++) {
        uint8_t *e = TEXTABLE + slot_of(p) * TEXENT;
        *(void **)(e + 0) = g_d3dtex[p];
        *(void **)(e + 4) = g_surf[p];
        *(uint32_t *)(e + 0x18) = g_page;
        *(uint32_t *)(e + 0x1c) = g_page;
        e[0x24] = 0;
        e[0x26] = 1; /* 解放処理の対象外であることの印 */
    }
}

static int ensure_textures(void)
{
    if (!g_font_ok) return 0;
    void *dd = LPDD, *dev = LPD3DDEV;
    if (!dd || !dev) return 0;
    if (g_tex_ok && dd == g_tex_dd && dev == g_tex_dev) {
        if (NTEXTURES > slot_of(0)) return 0; /* レベルのテクスチャが多すぎて衝突する */
        for (uint32_t p = 0; p < g_npages; p++) {
            if (((islost_t)VT(g_surf[p], 24))(g_surf[p]) != 0) {
                ((restore_t)VT(g_surf[p], 27))(g_surf[p]);
                fill_surface(g_surf[p], p);
            }
        }
        put_table();
        return 1;
    }
    /* 作り直し（デバイスが変わったときの古いものは、持ち主が消えている可能性があるので触らない） */
    g_tex_ok = 0;
    int n = NTEXTURES;
    if (n > slot_of(0)) return 0;
    void *ref = NULL;
    for (int i = n - 1; i >= 1 && !ref; i--) ref = *(void **)(TEXTABLE + i * TEXENT + 4);
    if (!ref) return 0;
    uint8_t rdesc[0x7c];
    memset(rdesc, 0, sizeof rdesc);
    *(DWORD *)rdesc = 0x7c;
    if (((getdesc_t)VT(ref, 22))(ref, rdesc) != 0) return 0;
    uint32_t bpp = *(uint32_t *)(rdesc + 0x48 + 12);
    if (bpp != 16 && bpp != 32) {
        jlog("未対応のテクスチャ形式（%u bit）", bpp);
        return 0;
    }
    for (uint32_t p = 0; p < g_npages; p++) {
        uint8_t desc[0x7c];
        memset(desc, 0, sizeof desc);
        *(DWORD *)(desc + 0x00) = 0x7c;
        *(DWORD *)(desc + 0x04) = 0x1007; /* CAPS|HEIGHT|WIDTH|PIXELFORMAT */
        *(DWORD *)(desc + 0x08) = g_page;
        *(DWORD *)(desc + 0x0c) = g_page;
        memcpy(desc + 0x48, rdesc + 0x48, 32);
        if (HWFLAGS & 0x80) {
            *(DWORD *)(desc + 0x68) = 0x1000; /* TEXTURE */
            *(DWORD *)(desc + 0x6c) = 0x10;   /* TEXTUREMANAGE */
        } else {
            *(DWORD *)(desc + 0x68) = 0x1800; /* TEXTURE|SYSTEMMEMORY */
        }
        void *surf = NULL, *tex = NULL;
        DXCREATESURF(dd, desc, &surf);
        if (!surf) {
            jlog("日本語フォントのテクスチャを作れません（%ux%u）", g_page, g_page);
            return 0;
        }
        if (!fill_surface(surf, p) || ((qi_t)VT(surf, 0))(surf, IID_D3DTEX2, &tex) != 0 || !tex) {
            ((release_t)VT(surf, 2))(surf);
            jlog("日本語フォントのテクスチャの準備に失敗しました");
            return 0;
        }
        g_surf[p] = surf;
        g_d3dtex[p] = tex;
    }
    g_tex_dd = dd;
    g_tex_dev = dev;
    g_tex_ok = 1;
    put_table();
    return 1;
}

/* ---------------------------------------------------------------- 日本語の寸法と描画 */

static float sx_unit(void) { return (float)(WINXMAX + 1) / 320.0f; } /* 横方向 1 単位の px（縦 240 基準の単位に合わせる） */
static float sy_unit(void) { return (float)(WINYMAX + 1) / 240.0f; }

static float jp_scale(int credit) { return credit ? 3.0f : (SCALEFLAG ? cfg_small_pct / 100.0f : 1.0f); }

static int jp_advance(int g, int credit)
{
    float em_w = cfg_size10 / 10.0f * sx_unit() * jp_scale(credit);
    float adv = g_glyphs[g].adv4 / 4.0f / (float)g_em * em_w;
    adv += cfg_space10 / 10.0f * (float)(WINXMAX + 1) / 640.0f;
    return (int)(adv + 0.5f);
}

static void jp_extent(int credit, int *top, int *bot)
{
    float em_h = cfg_size10 / 10.0f * sy_unit();
    float base = cfg_base10 / 10.0f * sy_unit();
    /* クレジットの上下は元の処理と同じく拡大しない値で返す */
    float sc = credit ? 1.0f : jp_scale(0);
    *top = (int)(base - 0.88f * em_h * sc);
    *bot = (int)(base + 0.12f * em_h * sc + 0.999f);
}

static void draw_jp(int x, int y, int col, int g, int credit)
{
    if (!ensure_textures()) return;
    float sc = jp_scale(credit);
    float em_w = cfg_size10 / 10.0f * sx_unit() * sc;
    float em_h = cfg_size10 / 10.0f * sy_unit() * sc;
    float base = cfg_base10 / 10.0f * sy_unit() * sc;
    float asc = (float)(int)(g_em * 0.88f + 0.5f); /* build_font.py と同じ */
    float fx = (float)(WINXMIN + x) - g_margin / (float)g_em * em_w;
    float fy = (float)(WINYMIN + y) + base - (g_margin + asc) / (float)g_em * em_h;
    int x1 = (int)(fx + 0.5f), y1 = (int)(fy + 0.5f);
    int x2 = (int)(fx + g_cell / (float)g_em * em_w + 0.5f);
    int y2 = (int)(fy + g_cell / (float)g_em * em_h + 0.5f);
    if (credit && (y2 < 0 || y1 > WINYMAX)) return;

    uint32_t page = g / (g_cols * g_cols), k = g % (g_cols * g_cols);
    float inv = 1.0f / (float)g_page;
    float u1 = (k % g_cols) * g_cell * inv + 0.5f * inv, v1 = (k / g_cols) * g_cell * inv + 0.5f * inv;
    float u2 = u1 + (g_cell - 1) * inv, v2 = v1 + (g_cell - 1) * inv;

    __attribute__((aligned(16))) uint8_t v[4 * 32];
    memset(v, 0, sizeof v);
    int z = credit ? (int)(F_MZNEAR + CREDIT_ZADD) : (int)F_MZNEAR;
    SETXY4(v, x1, y1, x2, y1, x2, y2, x1, y2, z, CLIPFLAGS);

    int ci = (col & 0xffff) * 16;
    uint32_t ct = FONTSHADES[(ci + cfg_shade_top) * 2], st = FONTSHADES[(ci + cfg_shade_top) * 2 + 1];
    uint32_t cb = FONTSHADES[(ci + cfg_shade_bottom) * 2], sb = FONTSHADES[(ci + cfg_shade_bottom) * 2 + 1];
    if (credit) {
        ct = (ct & 0xffffff) | 0x20000000;
        cb = (cb & 0xffffff) | 0x20000000;
        st = sb = 0xff000000;
    }
    for (int i = 0; i < 4; i++) {
        *(uint32_t *)(v + i * 32 + 16) = i < 2 ? ct : cb;
        *(uint32_t *)(v + i * 32 + 20) = i < 2 ? st : sb;
    }
    TEXTURESTRUCT tex;
    tex.drawtype = credit ? 3 : 1;
    tex.tpage = (uint16_t)slot_of(page);
    tex.flag = 0;
    tex.u1 = u1; tex.v1 = v1;
    tex.u2 = u2; tex.v2 = v1;
    tex.u3 = u2; tex.v3 = v2;
    tex.u4 = u1; tex.v4 = v2;
    NPOLYTYPE = 4;
    if (credit) ADDQUAD_CREDITS(v, 0, 1, 2, 3, &tex, 1);
    else ADDQUAD(v, 0, 1, 2, 3, &tex, 0);
}

/* ---------------------------------------------------------------- 文字列の幅と描画（元の処理の置き換え） */

static int space_px(void) { return (int)((float)(WINXMAX + 1) * 0.0015625f * 8.0f); }

static const CHARDEF *def_of(uint8_t c) { return c < 0x20 ? &CHARDEFS[74 + c] : &CHARDEFS[c - 0x21]; }

/* 改行または終端までの 1 行の幅。top/bottom は元の処理と同じ意味 */
static int str_len(const uint8_t *s, short *ptop, short *pbot, int credit)
{
    int w = 0, top = 0x400, bot = -0x400;
    int mul = credit ? 3 : 1;
    for (; *s && *s != '\n'; s++) {
        uint8_t c = *s;
        if (c == ' ') {
            w += space_px() * mul;
        } else if (c == '\t') {
            w += 40;
            if (top > -12) top = -12;
            if (bot < 2) bot = 2;
        } else if (c < 0x14) {
            /* 色の指定 */
        } else if (c >= 0x80) {
            if (g_font_ok && is_jp(s)) {
                int g = jp_glyph(s);
                s++;
                if (g < 0) continue;
                int t, b;
                w += jp_advance(g, credit);
                jp_extent(credit, &t, &b);
                if (t < top) top = t;
                if (b > bot) bot = b;
            }
        } else {
            const CHARDEF *d = def_of(c);
            if (credit) w += d->w * 3;
            else if (SCALEFLAG) w += d->w - d->w / 4;
            else w += d->w;
            if (d->YOffset < top) top = d->YOffset;
            if (d->YOffset + d->h > bot) bot = d->YOffset + d->h;
        }
    }
    if (ptop) *ptop = (short)top;
    if (pbot) *pbot = (short)bot;
    return w;
}

/* ---- 禁則処理つき自動改行 */

static int is_no_start(uint32_t cp)
{
    static const WCHAR list[] = L"、。，．・：；？！ー―…‥）」』】〉》〕］｝ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ々ゝゞヽヾ～〜！？％％";
    for (const WCHAR *p = list; *p; p++)
        if (*p == cp) return 1;
    return cp == ')' || cp == ']' || cp == '}' || cp == ',' || cp == '.' || cp == '!' || cp == '?' || cp == ':' ||
           cp == ';' || cp == '%';
}
static int is_no_end(uint32_t cp)
{
    static const WCHAR list[] = L"（「『【〈《〔［｛";
    for (const WCHAR *p = list; *p; p++)
        if (*p == cp) return 1;
    return cp == '(' || cp == '[' || cp == '{';
}

typedef struct {
    int pos, len; /* 元の文字列中の位置と長さ（バイト） */
    int w;        /* 幅 */
    uint32_t cp;  /* 先頭の文字（禁則判定用） */
    uint32_t lastcp; /* 末尾の文字 */
    int space;    /* 空白 1 文字 */
} TOKEN;

static uint32_t tok_cp(const uint8_t *s)
{
    if (s[0] >= 0x80 && g_font_ok && is_jp(s)) {
        int g = jp_glyph(s);
        return g >= 0 ? g_glyphs[g].cp : '?';
    }
    return s[0];
}

static uint8_t g_wrapbuf[4096];

/* 1 行が画面に収まらないときだけ、禁則を守って改行を入れた文字列を返す */
static const uint8_t *wrap_text(const uint8_t *s, int x, unsigned flags, int credit)
{
    if (!cfg_wrap || !g_font_ok || credit) return s;
    size_t n = strlen((const char *)s);
    if (n == 0 || n * 2 + 2 > sizeof g_wrapbuf) return s;
    int has_jp = 0;
    for (size_t i = 0; i + 1 < n; i++)
        if (is_jp(s + i)) {
            has_jp = 1;
            break;
        }
    if (!has_jp) return s;

    int scrw = WINXMAX + 1;
    int margin = scrw / 40;
    int limit;
    if (flags & 0x8000) limit = scrw - 2 * margin;
    else if (flags & 0x4000) limit = x - margin;
    else limit = scrw - margin - x;
    if (limit < scrw / 4) limit = scrw / 4;

    /* まず各行が収まるか確かめる */
    int need = 0;
    for (const uint8_t *p = s; *p;) {
        if (str_len(p, NULL, NULL, credit) > limit) {
            need = 1;
            break;
        }
        while (*p && *p != '\n') p++;
        if (*p) p++;
    }
    if (!need) return s;

    static TOKEN tk[2048];
    size_t out = 0;
    const uint8_t *line = s;
    while (1) {
        const uint8_t *le = line;
        while (*le && *le != '\n') le++;
        /* 行をトークンに分ける */
        int nt = 0;
        for (const uint8_t *p = line; p < le && nt < 2048;) {
            TOKEN *t = &tk[nt++];
            t->pos = (int)(p - s);
            t->space = (*p == ' ');
            t->cp = tok_cp(p);
            int len = (p[0] >= 0x80 && p + 1 < le && is_jp(p)) ? 2 : 1;
            if (len == 1 && p[0] > ' ' && p[0] < 0x80) {
                /* 英数字は空白までをひとまとまりにする */
                while (p + len < le && p[len] > ' ' && p[len] < 0x80) len++;
            }
            t->len = len;
            uint8_t tmp[256];
            int cl = len < 255 ? len : 255;
            memcpy(tmp, p, cl);
            tmp[cl] = 0;
            t->w = str_len(tmp, NULL, NULL, credit);
            t->lastcp = len == 2 && is_jp(p) ? t->cp : p[len - 1];
            p += len;
        }
        int start = 0;
        while (start < nt) {
            /* start から入るだけ入れる */
            int w = 0, end = start;
            while (end < nt && (w + tk[end].w <= limit || end == start)) w += tk[end++].w;
            if (end < nt) {
                /* end の前で切る。禁則に掛かれば前へずらす */
                int brk = end;
                while (brk > start + 1) {
                    uint32_t a = tk[brk - 1].lastcp, b = tk[brk].cp;
                    int ascii_pair = a < 0x80 && b < 0x80 && !tk[brk].space && !tk[brk - 1].space;
                    if (!ascii_pair && !is_no_start(b) && !is_no_end(a)) break;
                    brk--;
                }
                if (brk == start + 1 && end > start + 1) {
                    /* 前へずらしても切れないときは、行末に 1 文字までのぶら下げを許す */
                    brk = end;
                    if (brk < nt && is_no_start(tk[brk].cp)) brk++;
                }
                end = brk;
            }
            /* 書き出し（行頭・行末の空白は落とす） */
            int a = start, b = end;
            while (a < b && tk[a].space && start != 0) a++;
            while (b > a && tk[b - 1].space && end < nt) b--;
            for (int i = a; i < b; i++) {
                memcpy(g_wrapbuf + out, s + tk[i].pos, tk[i].len);
                out += tk[i].len;
            }
            start = end;
            if (start < nt) g_wrapbuf[out++] = '\n';
        }
        if (!*le) break;
        g_wrapbuf[out++] = '\n';
        line = le + 1;
    }
    g_wrapbuf[out] = 0;
    return g_wrapbuf;
}

/* ---- exe 内の英語文字列の置き換え（push imm32 の即値を差し替える） */

typedef struct {
    uint32_t orig;    /* 元の文字列のアドレス */
    uint32_t site[2]; /* 即値の位置 */
} EXESTR;
static const EXESTR g_exestr[] = {
    {0x517cd8, {0x4aff9e, 0}}, /* Gallery */
    {0x517d18, {0x4b1ca0, 0}}, /* \x19 Previous */
    {0x517d28, {0x4b1c93, 0}}, /* \x19 Previous / Next \x1b */
    {0x517d40, {0x4b1c76, 0}}, /* Next \x1b */
};

/* ---- 置き換え後の関数 */

static void print_common(int x, int y, int col, const uint8_t *s, unsigned flags, int credit)
{
    if (!s) return;
    if (!credit && (flags & 0x2000) && (FRAMECOUNTER & 0x10)) return;
    SCALEFLAG = (flags >> 12) & 1;
    s = wrap_text(s, x, flags, credit);
    short top, bot;
    int w = str_len(s, NULL, &bot, credit);
    int prevbot = bot;
    int cx = x;
    if (flags & 0x8000) cx = x - w / 2;
    else if (flags & 0x4000) cx = x - w;
    for (const uint8_t *p = s; *p; p++) {
        uint8_t c = *p;
        if (c == '\n') {
            if (p[1] == '\n') {
                prevbot = 0;
                y += 16;
            } else {
                w = str_len(p + 1, &top, &bot, credit);
                cx = x;
                if (flags & 0x8000) cx = x - w / 2;
                else if (flags & 0x4000) cx = x - w;
                y = y + prevbot - top + 2;
                prevbot = bot;
            }
        } else if (c == ' ') {
            if (SCALEFLAG) cx += 6;
            else cx += space_px() * (credit ? 3 : 1);
        } else if (c == '\t') {
            cx += 40;
        } else if (c < 0x14) {
            col = c - 1;
        } else if (c >= 0x80) {
            if (g_font_ok && is_jp(p)) {
                int g = jp_glyph(p);
                p++;
                if (g >= 0) {
                    draw_jp(cx, y, col & 0xff, g, credit);
                    cx += jp_advance(g, credit);
                }
            }
        } else {
            CHARDEF *d = (CHARDEF *)def_of(c);
            if (credit) {
                DRAWCHAR_S(cx, y, col & 0xff, d, 3);
                cx += d->w * 3;
            } else {
                DRAWCHAR(cx, y, col & 0xff, d);
                cx += SCALEFLAG ? d->w - d->w / 4 : d->w;
            }
        }
    }
    SCALEFLAG = 0;
}

static void __cdecl hk_PrintString(int x, int y, int col, const char *s, int flags)
{
    /* 元の関数は x・y を 16 ビットで受け取る。呼び出し側が上位 16 ビットにごみを残すことがある（タイトルメニュー等） */
    print_common((short)x, (short)y, col & 0xff, (const uint8_t *)s, (unsigned)flags & 0xffff, 0);
}
static void __cdecl hk_PrintStringCredits(int x, int y, int col, const char *s, int flags)
{
    /* 元の関数は x・y を 16 ビットで受け取る。呼び出し側が上位 16 ビットにごみを残すことがある（タイトルメニュー等） */
    print_common((short)x, (short)y, col & 0xff, (const uint8_t *)s, (unsigned)flags & 0xffff, 1);
}
static int __cdecl hk_GetStringLength(const char *s, short *top, short *bot)
{
    return str_len((const uint8_t *)s, top, bot, 0);
}
static int __cdecl hk_GetStringLengthCredits(const char *s, short *top, short *bot)
{
    return str_len((const uint8_t *)s, top, bot, 1);
}

/* ---------------------------------------------------------------- 文字列ファイル → DAT */

#define NSTR 309
static uint8_t *g_dat;
static DWORD g_datlen;

static int parse_escapes(const char *src, int srclen, uint8_t *dst, int cap)
{
    int o = 0;
    for (int i = 0; i < srclen && o < cap - 2;) {
        uint8_t c = (uint8_t)src[i];
        if (c == '\\' && i + 1 < srclen) {
            char e = src[i + 1];
            if (e == 'n') { dst[o++] = '\n'; i += 2; continue; }
            if (e == 't') { dst[o++] = '\t'; i += 2; continue; }
            if (e == '\\') { dst[o++] = '\\'; i += 2; continue; }
            if (e == 'x' && i + 3 < srclen) {
                int v = 0, ok = 1;
                for (int k = 2; k < 4; k++) {
                    char h = src[i + k];
                    v <<= 4;
                    if (h >= '0' && h <= '9') v |= h - '0';
                    else if (h >= 'a' && h <= 'f') v |= h - 'a' + 10;
                    else if (h >= 'A' && h <= 'F') v |= h - 'A' + 10;
                    else ok = 0;
                }
                if (ok && v) { dst[o++] = (uint8_t)v; i += 4; continue; }
            }
        }
        if (c < 0x80) {
            dst[o++] = c;
            i++;
            continue;
        }
        /* UTF-8 */
        uint32_t cp;
        int len;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; len = 4; }
        else { i++; continue; }
        if (i + len > srclen) break;
        for (int k = 1; k < len; k++) cp = (cp << 6) | ((uint8_t)src[i + k] & 0x3F);
        i += len;
        int g = glyph_of(cp);
        if (g < 0) {
            if (cp == 0x3000) { dst[o++] = ' '; dst[o++] = ' '; continue; }
            dst[o++] = '?';
            continue;
        }
        dst[o++] = enc_byte(g / 127);
        dst[o++] = enc_byte(g % 127);
    }
    dst[o] = 0;
    return o;
}

static uint8_t *g_str[NSTR];
static int g_strlen[NSTR];
static uint8_t *g_exetrans[sizeof g_exestr / sizeof g_exestr[0]];

static int load_strings(void)
{
    DWORD size;
    char *t = read_file(L"strings.txt", &size);
    if (!t) {
        jlog("strings.txt を開けません");
        return 0;
    }
    char *p = t;
    if (size >= 3 && (uint8_t)p[0] == 0xEF && (uint8_t)p[1] == 0xBB && (uint8_t)p[2] == 0xBF) p += 3;
    static uint8_t tmp[8192];
    while (*p) {
        char *e = p;
        while (*e && *e != '\n') e++;
        int len = (int)(e - p);
        if (len && p[len - 1] == '\r') len--;
        if (len && p[0] != '#') {
            char *eq = memchr(p, '=', len);
            if (eq) {
                int klen = (int)(eq - p);
                const char *val = eq + 1;
                int vlen = len - klen - 1;
                if (klen > 4 && !memcmp(p, "exe:", 4)) {
                    uint32_t a = 0;
                    for (int k = 4; k < klen; k++) {
                        char h = p[k];
                        a <<= 4;
                        if (h >= '0' && h <= '9') a |= h - '0';
                        else if (h >= 'a' && h <= 'f') a |= h - 'a' + 10;
                        else if (h >= 'A' && h <= 'F') a |= h - 'A' + 10;
                    }
                    for (size_t k = 0; k < sizeof g_exestr / sizeof g_exestr[0]; k++)
                        if (g_exestr[k].orig == a) {
                            int o = parse_escapes(val, vlen, tmp, sizeof tmp);
                            g_exetrans[k] = HeapAlloc(GetProcessHeap(), 0, o + 1);
                            memcpy(g_exetrans[k], tmp, o + 1);
                        }
                } else {
                    int id = 0, ok = klen > 0;
                    for (int k = 0; k < klen; k++) {
                        if (p[k] < '0' || p[k] > '9') ok = 0;
                        id = id * 10 + (p[k] - '0');
                    }
                    if (ok && id < NSTR) {
                        int o = parse_escapes(val, vlen, tmp, sizeof tmp);
                        g_str[id] = HeapAlloc(GetProcessHeap(), 0, o + 1);
                        memcpy(g_str[id], tmp, o + 1);
                        g_strlen[id] = o;
                    }
                }
            }
        }
        p = *e ? e + 1 : e;
    }
    /* strings.txt にない ID（英語のままでよいデバッグ用の項目など）は、ゲームの ENGLISH.DAT の英語を使う */
    int missing = 0;
    for (int i = 0; i < NSTR; i++) missing += !g_str[i];
    if (missing) {
        DWORD esz;
        uint8_t *e = read_file(L"..\\ENGLISH.DAT", &esz);
        if (e && esz >= 12 + NSTR * 2) {
            const uint16_t *eh = (const uint16_t *)e;
            DWORD base = 12 + NSTR * 2;
            if (eh[0] + eh[1] + eh[2] == NSTR)
                for (int i = 0; i < NSTR; i++) {
                    if (g_str[i]) continue;
                    DWORD o = base + eh[6 + i], n = 0;
                    while (o + n < esz && e[o + n]) n++;
                    if (o + n >= esz) break;
                    g_str[i] = HeapAlloc(GetProcessHeap(), 0, n + 1);
                    for (DWORD j = 0; j < n; j++) g_str[i][j] = e[o + j] ^ 0xA5;
                    g_str[i][n] = 0;
                    g_strlen[i] = (int)n;
                }
        }
        if (e) HeapFree(GetProcessHeap(), 0, e);
    }
    for (int i = 0; i < NSTR; i++)
        if (!g_str[i]) {
            jlog("strings.txt と ENGLISH.DAT のどちらにも ID %d がありません", i);
            return 0;
        }
    /* DAT を組み立てる（ヘッダ u16×6、オフセット u16×309、本文。本文は 0xA5 で XOR、最後の 1 件はそのまま） */
    static const int counts[3] = {195, 56, 58};
    DWORD total = 0;
    for (int i = 0; i < NSTR; i++) total += g_strlen[i] + 1;
    if (total > 0xffff) {
        jlog("文字列の合計が大きすぎます（%u バイト）", total);
        return 0;
    }
    g_datlen = 12 + NSTR * 2 + total;
    g_dat = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, g_datlen);
    uint16_t *hdr = (uint16_t *)g_dat;
    uint16_t *offs = hdr + 6;
    uint8_t *body = g_dat + 12 + NSTR * 2;
    int id = 0;
    DWORD o = 0;
    for (int sct = 0; sct < 3; sct++) {
        DWORD start = o;
        hdr[sct] = (uint16_t)counts[sct];
        for (int k = 0; k < counts[sct]; k++, id++) {
            offs[id] = (uint16_t)o;
            for (int j = 0; j < g_strlen[id]; j++) body[o + j] = (uint8_t)(id < NSTR - 1 ? g_str[id][j] ^ 0xA5 : g_str[id][j]);
            o += g_strlen[id] + 1;
        }
        hdr[3 + sct] = (uint16_t)(o - start);
    }
    return 1;
}

static int ends_with_ci(const char *s, const char *suf)
{
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && !lstrcmpiA(s + a - b, suf);
}

static int __cdecl hk_LoadFile(const char *name, void **ptr)
{
    if (g_dat && name && ptr && ends_with_ci(name, "ENGLISH.DAT")) {
        void *p = *ptr;
        if (!p) {
            p = GAME_MALLOC(g_datlen);
            if (!p) return 0;
            *ptr = p;
        }
        memcpy(p, g_dat, g_datlen);
        return (int)g_datlen;
    }
    return LOADFILE(name, ptr);
}

#include "subs.inc"

/* ---------------------------------------------------------------- セットアップ画面（Win32） */

typedef LRESULT(WINAPI *sendmsg_t)(HWND, UINT, WPARAM, LPARAM);
typedef int(WINAPI *msgbox_t)(HWND, LPCSTR, LPCSTR, UINT);
static sendmsg_t g_SendMessageA;
static msgbox_t g_MessageBoxA;

static int has_jp(const char *s)
{
    if (!s || !g_font_ok) return 0;
    for (const uint8_t *p = (const uint8_t *)s; p[0] && p[1]; p++)
        if (is_jp(p)) return 1;
    return 0;
}

static void to_wide(const char *s, WCHAR *out, int cap)
{
    int o = 0;
    for (const uint8_t *p = (const uint8_t *)s; *p && o < cap - 1; p++) {
        if (is_jp(p)) {
            int g = jp_glyph(p);
            p++;
            uint32_t cp = g >= 0 ? g_glyphs[g].cp : '?';
            out[o++] = cp < 0x10000 ? (WCHAR)cp : L'?';
        } else {
            out[o++] = *p;
        }
    }
    out[o] = 0;
}

static LRESULT WINAPI hk_SendMessageA(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_SETTEXT:
    case CB_ADDSTRING:
    case CB_INSERTSTRING:
    case CB_FINDSTRING:
    case CB_FINDSTRINGEXACT:
    case CB_SELECTSTRING:
    case LB_ADDSTRING:
    case LB_INSERTSTRING:
    case LB_FINDSTRING:
    case LB_FINDSTRINGEXACT:
    case LB_SELECTSTRING:
        if (l && has_jp((const char *)l)) {
            WCHAR buf[1024];
            to_wide((const char *)l, buf, 1024);
            return SendMessageW(h, m, w, (LPARAM)buf);
        }
        break;
    }
    return g_SendMessageA(h, m, w, l);
}

static int WINAPI hk_MessageBoxA(HWND h, LPCSTR text, LPCSTR cap, UINT type)
{
    if (has_jp(text) || has_jp(cap)) {
        WCHAR t[1024], c[256];
        to_wide(text ? text : "", t, 1024);
        to_wide(cap ? cap : "", c, 256);
        return MessageBoxW(h, t, c, type);
    }
    return g_MessageBoxA(h, text, cap, type);
}

/* ---------------------------------------------------------------- 初期化 */

static int read_cfg(const WCHAR *key, int def)
{
    WCHAR ini[MAX_PATH];
    lstrcpyW(ini, g_dir);
    lstrcatW(ini, L"tr5jp.ini");
    return (int)GetPrivateProfileIntW(L"font", key, def, ini);
}
static int read_cfg_sub(const WCHAR *key, int def)
{
    WCHAR ini[MAX_PATH];
    lstrcpyW(ini, g_dir);
    lstrcatW(ini, L"tr5jp.ini");
    return (int)GetPrivateProfileIntW(L"subtitle", key, def, ini);
}

static int check_exe(void)
{
    if ((uintptr_t)GetModuleHandleW(NULL) != 0x400000) return 0;
    static const struct {
        uintptr_t th, to;
    } t[] = {
        {TH_PRINTSTRING, 0x480bc0}, {TH_GETSTRLEN, 0x480910}, {TH_PRINTSTRING_C, 0x4924b0},
        {TH_GETSTRLEN_C, 0x4922e0}, {TH_LOADFILE, 0x4a3e10},   {0x401ebf, 0x4805d0},
        {0x40255e, 0x491fe0},       {0x402955, 0x4c05b0},     {0x401a6e, 0x4bc7f0},
    };
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((void *)0x402261, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return 0;
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
        if (thunk_target(t[i].th) != t[i].to) return 0;
    /* 文字列や表の中身も確かめる */
    if (memcmp((const void *)0x517cd8, "Gallery", 8)) return 0;
    if (memcmp((const void *)0x517d28, "\x19 Previous / Next \x1b", 20)) return 0;
    for (size_t k = 0; k < sizeof g_exestr / sizeof g_exestr[0]; k++)
        if (*(const uint32_t *)g_exestr[k].site[0] != g_exestr[k].orig) return 0;
    return 1;
}

/* ---------------------------------------------------------------- ジョイスティックの遊び
 * ゲームは軸を -1000〜1000 に設定し、±8 を超えると押されたとみなす（0x4a9336 付近）。DirectInput の遊びも
 * 設定しないため、今のコントローラーはスティックを離していても少しずれた値を返し、押しっぱなしの扱いになる。
 * 軸ごとの範囲を設定するコールバック（EnumObjects、サンク 0x402e3c → 0x4a2c80）の後で DIPROP_DEADZONE を足す。 */
#define TH_JOYAXIS 0x402e3c
#define JOY_AXIS_ORIG 0x4a2c80
static int cfg_joy_dead = 25; /* % */
typedef BOOL(__stdcall *joyaxis_t)(const void *, void *);
typedef HRESULT(__stdcall *setprop_t)(void *, const void *, const void *);
static BOOL __stdcall hk_JoyAxis(const void *inst, void *ctx)
{
    BOOL r = ((joyaxis_t)JOY_AXIS_ORIG)(inst, ctx);
    uint8_t *in = *(uint8_t **)0x86bd94;
    void *dev = in ? *(void **)(in + 0x60) : NULL;
    if (dev && inst) {
        DWORD pd[5] = {0x14, 0x10, *(const DWORD *)((const uint8_t *)inst + 0x14), 1 /* DIPH_BYOFFSET */,
                       (DWORD)cfg_joy_dead * 100};
        ((setprop_t)VT(dev, 6))(dev, (const void *)5 /* DIPROP_DEADZONE */, pd);
    }
    return r;
}
static void init_joy(void)
{
    WCHAR ini[MAX_PATH];
    lstrcpyW(ini, g_dir);
    lstrcatW(ini, L"tr5jp.ini");
    cfg_joy_dead = (int)GetPrivateProfileIntW(L"joystick", L"deadzone", cfg_joy_dead, ini);
    if (cfg_joy_dead <= 0) return;
    if (cfg_joy_dead > 90) cfg_joy_dead = 90;
    if (thunk_target(TH_JOYAXIS) == JOY_AXIS_ORIG) set_thunk(TH_JOYAXIS, (void *)hk_JoyAxis);
}

static void init(HMODULE self)
{
    WCHAR path[MAX_PATH];
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    while (n && path[n - 1] != L'\\') n--;
    path[n] = 0;
    lstrcpyW(g_dir, path);
    lstrcatW(g_dir, L"TR5JP\\");

    if (!check_exe()) {
        jlog("PCTomb5.exe が対応版ではないため、日本語化を行いません");
        return;
    }
    init_joy(); /* 日本語化と関係なく、フォントの読み込みに失敗しても行う */
    cfg_size10 = read_cfg(L"size10", cfg_size10);
    cfg_base10 = read_cfg(L"base10", cfg_base10);
    cfg_space10 = read_cfg(L"spacing10", cfg_space10);
    cfg_small_pct = read_cfg(L"small_percent", cfg_small_pct);
    cfg_wrap = read_cfg(L"wrap", cfg_wrap);
    if (cfg_size10 < 40 || cfg_size10 > 400) cfg_size10 = 130;
    cfg_subs = read_cfg_sub(L"event", cfg_subs);
    cfg_subs_movie = read_cfg_sub(L"movie", cfg_subs_movie);
    cfg_sub_col = read_cfg_sub(L"color", cfg_sub_col);
    cfg_sub_bottom10 = read_cfg_sub(L"bottom10", cfg_sub_bottom10);
    cfg_movie_px = read_cfg_sub(L"movie_size", cfg_movie_px);
    cfg_movie_bottom = read_cfg_sub(L"movie_bottom", cfg_movie_bottom);
    if (cfg_movie_px < 10 || cfg_movie_px > 80) cfg_movie_px = 26;
    if (cfg_sub_col < 0 || cfg_sub_col > 15) cfg_sub_col = 0;

    g_font_ok = load_font();
    if (!g_font_ok) return;
    if (!load_strings()) return;

    set_thunk(TH_PRINTSTRING, (void *)hk_PrintString);
    set_thunk(TH_GETSTRLEN, (void *)hk_GetStringLength);
    set_thunk(TH_PRINTSTRING_C, (void *)hk_PrintStringCredits);
    set_thunk(TH_GETSTRLEN_C, (void *)hk_GetStringLengthCredits);
    set_thunk(TH_LOADFILE, (void *)hk_LoadFile);

    for (size_t k = 0; k < sizeof g_exestr / sizeof g_exestr[0]; k++) {
        if (!g_exetrans[k]) continue;
        uint32_t v = (uint32_t)(uintptr_t)g_exetrans[k];
        for (int j = 0; j < 2 && g_exestr[k].site[j]; j++) patch_bytes(g_exestr[k].site[j], &v, 4);
    }

    g_SendMessageA = *(sendmsg_t *)IAT_SENDMESSAGEA;
    g_MessageBoxA = *(msgbox_t *)IAT_MESSAGEBOXA;
    void *f1 = (void *)hk_SendMessageA, *f2 = (void *)hk_MessageBoxA;
    if (g_SendMessageA) patch_bytes(IAT_SENDMESSAGEA, &f1, 4);
    if (g_MessageBoxA) patch_bytes(IAT_MESSAGEBOXA, &f2, 4);

    init_subs();
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r)
{
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        init(h);
    }
    return TRUE;
}

#ifdef TR5JP_TEST
/* tr5jp_test.exe dat <TR5JP フォルダ\> <出力> : strings.txt（と ..\ENGLISH.DAT）から組み立てた DAT を書き出す */
static int test_dat(char **argv)
{
    MultiByteToWideChar(CP_ACP, 0, argv[2], -1, g_dir, MAX_PATH);
    g_font_ok = load_font();
    if (!load_strings()) return 2;
    HANDLE h = CreateFileA(argv[3], GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, g_dat, g_datlen, &w, NULL);
    CloseHandle(h);
    return 0;
}
/* 試験用: ゲームなしでムービー字幕の描画を確かめる（tr5jp_test.exe <TR5JP フォルダ\> <名前> <秒> <出力.bmp> <型>） */
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "dat")) return test_dat(argv);
    if (argc < 6) return 1;
    MultiByteToWideChar(CP_ACP, 0, argv[1], -1, g_dir, MAX_PATH);
    if (!load_font() || !load_subs()) return 2;
    int set = set_of(argv[2]);
    const CUE *c = find_cue(set, (int)(atof(argv[3]) * 1000));
    if (!c) return 3;
    int type = atoi(argv[5]), bpp = bpp_of(type), W = 640, H = 480, pitch = W * bpp;
    uint8_t *buf = calloc(pitch, H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int v = (y >= 60 && y < 420) ? (x * 255 / W) : 0; /* 上下は黒帯、中はグラデーション */
            uint8_t *p = buf + y * pitch + x * bpp;
            if (bpp == 4) p[0] = p[1] = p[2] = (uint8_t)v;
            else if (type == 10) *(uint16_t *)p = (uint16_t)(((v >> 3) << 11) | ((v >> 2) << 5) | (v >> 3));
            else *(uint16_t *)p = (uint16_t)(((v >> 3) << 10) | ((v >> 3) << 5) | (v >> 3));
        }
    draw_movie_sub(buf, pitch, W, H, type, c->text);
    FILE *f = fopen(argv[4], "wb");
    uint32_t rs = W * 3, hdr[13] = {0};
    uint8_t bm[2] = {'B', 'M'};
    fwrite(bm, 1, 2, f);
    hdr[0] = 54 + rs * H; hdr[2] = 54; hdr[3] = 40; hdr[4] = W; hdr[5] = (uint32_t)-H; hdr[6] = 1 | (24 << 16);
    fwrite(hdr, 4, 13, f);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = buf + y * pitch + x * bpp, o[3];
            if (bpp == 4) { o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; }
            else if (type == 10) { uint16_t v = *(uint16_t *)p; o[0] = (v & 31) << 3; o[1] = ((v >> 5) & 63) << 2; o[2] = (v >> 11) << 3; }
            else { uint16_t v = *(uint16_t *)p; o[0] = (v & 31) << 3; o[1] = ((v >> 5) & 31) << 3; o[2] = ((v >> 10) & 31) << 3; }
            fwrite(o, 1, 3, f);
        }
    fclose(f);
    return 0;
}
#endif
