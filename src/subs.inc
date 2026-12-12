/* ---------------------------------------------------------------- 字幕（tr5jp.c から #include する）
 *
 * TR5JP\subs.txt（UTF-8）:
 *   [名前]                 … ムービーはファイル名（拡張子なし、例 fmv3）、イベント音声は wav 名（例 xa1_TL_02）
 *   開始秒-終了秒=本文     … 本文の改行は \n（build_subs.py が禁則つきで入れておく）
 * イベント音声: S_CDPlay（トラック番号）で始まりを知り、DirectSound バッファが再生中の時間だけ数える。
 *   毎フレーム DrawGameInfo の後で、ゲームの文字描画（print_common）を使って画面下に出す。
 * ムービー: BinkOpen で名前を覚え、BinkCopyToBuffer の直後に、ロック中の画面へソフトウェアで描く。
 */

typedef struct {
    int start, end; /* ミリ秒 */
    uint8_t *text;  /* グリフ番号の 2 バイト列（\n 区切り） */
} CUE;
typedef struct {
    char name[32];
    int first, count;
} SUBSET;

#define MAXSETS 256
static CUE *g_cues;
static int g_ncues;
static SUBSET g_sets[MAXSETS];
static int g_nsets;

static int cfg_subs = 1;          /* イベント音声の字幕 */
static int cfg_subs_movie = 1;    /* ムービーの字幕 */
static int cfg_sub_col = 0;       /* イベント字幕の文字色（ゲームの色番号） */
static int cfg_sub_bottom10 = 120; /* イベント字幕の下端の余白（縦 240 単位 × 10） */
static int cfg_movie_px = 26;     /* ムービー字幕の文字の大きさ（縦 480 での px） */
static int cfg_movie_bottom = 22; /* ムービー字幕の下端の余白（縦 480 での px） */

static int set_of(const char *name)
{
    for (int i = 0; i < g_nsets; i++)
        if (!lstrcmpiA(g_sets[i].name, name)) return i;
    return -1;
}

static int parse_ms(const char *p, const char *e)
{
    int v = 0, frac = 0, fd = 0, dot = 0;
    for (; p < e; p++) {
        if (*p == '.') dot = 1;
        else if (*p >= '0' && *p <= '9') {
            if (!dot) v = v * 10 + (*p - '0');
            else if (fd < 3) {
                frac = frac * 10 + (*p - '0');
                fd++;
            }
        } else if (*p != ' ') return -1;
    }
    while (fd < 3) {
        frac *= 10;
        fd++;
    }
    return v * 1000 + frac;
}

static int load_subs(void)
{
    DWORD size;
    char *t = read_file(L"subs.txt", &size);
    if (!t) {
        jlog("subs.txt がないため字幕を出しません");
        return 0;
    }
    char *p = t;
    if (size >= 3 && (uint8_t)p[0] == 0xEF && (uint8_t)p[1] == 0xBB && (uint8_t)p[2] == 0xBF) p += 3;
    int cap = 0;
    for (char *q = p; *q; q++)
        if (*q == '\n') cap++;
    g_cues = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(CUE) * (cap + 1));
    if (!g_cues) return 0;
    static uint8_t tmp[2048];
    SUBSET *cur = NULL;
    while (*p) {
        char *e = p;
        while (*e && *e != '\n') e++;
        int len = (int)(e - p);
        if (len && p[len - 1] == '\r') len--;
        if (len >= 3 && p[0] == '[' && p[len - 1] == ']' && g_nsets < MAXSETS && len - 2 < 32) {
            cur = &g_sets[g_nsets++];
            memcpy(cur->name, p + 1, len - 2);
            cur->name[len - 2] = 0;
            cur->first = g_ncues;
            cur->count = 0;
        } else if (len && p[0] != '#' && cur) {
            char *eq = memchr(p, '=', len), *dash = memchr(p, '-', len);
            if (eq && dash && dash < eq) {
                int a = parse_ms(p, dash), b = parse_ms(dash + 1, eq);
                if (a >= 0 && b > a && g_ncues < cap + 1) {
                    int o = parse_escapes(eq + 1, (int)(p + len - eq - 1), tmp, sizeof tmp);
                    CUE *c = &g_cues[g_ncues++];
                    c->start = a;
                    c->end = b;
                    c->text = HeapAlloc(GetProcessHeap(), 0, o + 1);
                    if (c->text) memcpy(c->text, tmp, o + 1);
                    else g_ncues--;
                    cur->count = g_ncues - cur->first;
                }
            }
        }
        p = *e ? e + 1 : e;
    }
    return g_ncues > 0;
}

static const CUE *find_cue(int set, int ms)
{
    if (set < 0) return NULL;
    const SUBSET *s = &g_sets[set];
    for (int i = s->first; i < s->first + s->count; i++)
        if (ms >= g_cues[i].start && ms < g_cues[i].end) return &g_cues[i];
    return NULL;
}

/* ---- イベント音声 */

typedef void(__cdecl *cdplay_t)(int, int);
typedef void(__cdecl *drawgameinfo_t)(int);
#define CDPLAY ((cdplay_t)0x493760)
#define DRAWGAMEINFO ((drawgameinfo_t)0x439c50)
#define TH_CDPLAY 0x401bd6
#define TH_DRAWGAMEINFO 0x402cca
#define XA_NAMES ((const char *const *)0x5108c0)
#define XA_COUNT 136
#define XA_CURTRACK (*(volatile int *)0x510b14)
#define XA_DSBUF (*(void *volatile *)0x579ffc)

static int g_au_track = -1, g_au_set = -1;
static double g_au_time;
static LARGE_INTEGER g_au_last, g_qpf;

static void __cdecl hk_CDPlay(int track, int mode)
{
    CDPLAY(track, mode);
    g_au_track = track;
    g_au_set = -1;
    g_au_time = 0;
    g_au_last.QuadPart = 0;
    if (track >= 0 && track < XA_COUNT && XA_NAMES[track]) {
        char name[40];
        lstrcpynA(name, XA_NAMES[track], sizeof name);
        char *dot = name;
        while (*dot && *dot != '.') dot++;
        *dot = 0;
        g_au_set = set_of(name);
    }
}

typedef HRESULT(WINAPI *getstatus_t)(void *, DWORD *);

static void draw_game_sub(const uint8_t *s)
{
    int n = 1;
    for (const uint8_t *p = s; *p; p++)
        if (*p == '\n') n++;
    short top, bot;
    str_len(s, &top, &bot, 0);
    int h = WINYMAX + 1;
    int margin = (int)(cfg_sub_bottom10 / 10.0f * h / 240.0f);
    int y = h - margin - bot - (n - 1) * (bot - top + 2);
    print_common((WINXMAX + 1) / 2, y, cfg_sub_col, s, 0x8000, 0);
}

static void __cdecl hk_DrawGameInfo(int timed)
{
    DRAWGAMEINFO(timed);
    if (g_au_set < 0) return;
    if (XA_CURTRACK != g_au_track) {
        g_au_set = -1;
        return;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    void *buf = XA_DSBUF;
    if (g_au_last.QuadPart && buf) {
        DWORD st = 0;
        if (((getstatus_t)VT(buf, 9))(buf, &st) == 0 && (st & 1))
            g_au_time += (double)(now.QuadPart - g_au_last.QuadPart) / (double)g_qpf.QuadPart;
    }
    g_au_last = now;
    const CUE *c = find_cue(g_au_set, (int)(g_au_time * 1000.0));
    if (c && c->text) draw_game_sub(c->text);
}

/* ---- ムービー */

#define IAT_BINKOPEN 0xef2a04
#define IAT_BINKCOPY 0xef29f4
typedef void *(WINAPI *binkopen_t)(const char *, uint32_t);
typedef int(WINAPI *binkcopy_t)(void *, void *, int, uint32_t, uint32_t, uint32_t, uint32_t);
static binkopen_t g_BinkOpen;
static binkcopy_t g_BinkCopyToBuffer;
static void *g_mv_bink;
static int g_mv_set = -1;

static void *WINAPI hk_BinkOpen(const char *name, uint32_t flags)
{
    void *b = g_BinkOpen(name, flags);
    g_mv_bink = b;
    g_mv_set = -1;
    if (b && name) {
        const char *base = name;
        for (const char *q = name; *q; q++)
            if (*q == '\\' || *q == '/' || *q == ':') base = q + 1;
        char nm[40];
        lstrcpynA(nm, base, sizeof nm);
        for (char *q = nm; *q; q++)
            if (*q == '.') *q = 0;
        g_mv_set = set_of(nm);
    }
    return b;
}

/* 1 ピクセルを明るさ l（0〜255）・不透明度 a（0〜255）で合成する。色は白黒だけなので RGB の並びは問わない */
static void blend_px(uint8_t *px, int type, int l, int a)
{
    switch (type) {
    case 1: case 2: /* 24 */
        for (int i = 0; i < 3; i++) px[i] = (uint8_t)(px[i] + (l - px[i]) * a / 255);
        break;
    case 3: case 4: case 5: case 6: /* 32 */
        for (int i = 0; i < 3; i++) px[i] = (uint8_t)(px[i] + (l - px[i]) * a / 255);
        break;
    case 10: case 11: case 12: { /* 565 / 655 / 664：どれも 16 ビット。565 として扱う */
        uint16_t v = *(uint16_t *)px;
        int r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
        r += ((l >> 3) - r) * a / 255;
        g += ((l >> 2) - g) * a / 255;
        b += ((l >> 3) - b) * a / 255;
        *(uint16_t *)px = (uint16_t)((r << 11) | (g << 5) | b);
        break;
    }
    case 8: case 9: { /* 5551 / 555 */
        uint16_t v = *(uint16_t *)px;
        int r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31;
        r += ((l >> 3) - r) * a / 255;
        g += ((l >> 3) - g) * a / 255;
        b += ((l >> 3) - b) * a / 255;
        *(uint16_t *)px = (uint16_t)((v & 0x8000) | (r << 10) | (g << 5) | b);
        break;
    }
    }
}

static int bpp_of(int type)
{
    if (type == 1 || type == 2) return 3;
    if (type >= 3 && type <= 6) return 4;
    if (type >= 7 && type <= 12) return 2;
    return 0;
}

/* アトラスから 1 点を双線形で取る。l・a は 0〜255 */
static void sample_glyph(int g, float u, float v, int *l, int *a)
{
    uint32_t per = g_cols * g_cols, page = g / per, k = g % per;
    int ox = (int)((k % g_cols) * g_cell), oy = (int)((k / g_cols) * g_cell);
    int x0 = (int)u, y0 = (int)v;
    float fx = u - x0, fy = v - y0;
    float sl = 0, sa = 0;
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            int xx = x0 + i, yy = y0 + j;
            if (xx < 0 || yy < 0 || xx >= (int)g_cell || yy >= (int)g_cell) continue;
            uint8_t c = g_pix[page][(oy + yy) * g_page + ox + xx];
            float w = (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
            float aa = (c & 15) / 15.0f;
            sa += aa * w;
            sl += (c >> 4) / 15.0f * aa * w; /* 不透明度を掛けた明るさ */
        }
    *a = (int)(sa * 255 + 0.5f);
    *l = sa > 0.001f ? (int)(sl / sa * 255 + 0.5f) : 0;
    if (*l > 255) *l = 255;
}

static int mv_line_width(const uint8_t *s, float scale)
{
    float w = 0;
    for (const uint8_t *p = s; *p && *p != '\n'; p++) {
        if (*p >= 0x80 && is_jp(p)) {
            int g = jp_glyph(p);
            p++;
            if (g >= 0) w += g_glyphs[g].adv4 / 4.0f * scale;
        } else if (*p == ' ') {
            w += g_em * 0.3f * scale;
        }
    }
    return (int)(w + 0.5f);
}

static void draw_movie_sub(uint8_t *dst, int pitch, int width, int height, int type, const uint8_t *s)
{
    int bpp = bpp_of(type);
    if (!bpp || !dst) return;
    float scale = (float)cfg_movie_px * height / 480.0f / (float)g_em; /* アトラス 1px → 画面 px */
    float inv = 1.0f / scale;
    int n = 1;
    for (const uint8_t *p = s; *p; p++)
        if (*p == '\n') n++;
    float lineh = g_em * scale * 1.25f;
    float asc = (float)(int)(g_em * 0.88f + 0.5f);
    /* 最終行のベースライン */
    float base_last = height - cfg_movie_bottom * height / 480.0f - g_em * 0.12f * scale;
    float base = base_last - (n - 1) * lineh;
    const uint8_t *line = s;
    while (1) {
        float x = (width - mv_line_width(line, scale)) / 2.0f;
        const uint8_t *p = line;
        for (; *p && *p != '\n'; p++) {
            if (*p >= 0x80 && is_jp(p)) {
                int g = jp_glyph(p);
                p++;
                if (g < 0) continue;
                /* セルの左上（画面座標） */
                float cx = x - g_margin * scale, cy = base - (g_margin + asc) * scale;
                int x1 = (int)cx, y1 = (int)cy;
                int x2 = (int)(cx + g_cell * scale + 1), y2 = (int)(cy + g_cell * scale + 1);
                if (x1 < 0) x1 = 0;
                if (y1 < 0) y1 = 0;
                if (x2 > width) x2 = width;
                if (y2 > height) y2 = height;
                for (int yy = y1; yy < y2; yy++) {
                    uint8_t *row = dst + (size_t)yy * pitch;
                    float v = (yy + 0.5f - cy) * inv - 0.5f;
                    for (int xx = x1; xx < x2; xx++) {
                        int l, a;
                        sample_glyph(g, (xx + 0.5f - cx) * inv - 0.5f, v, &l, &a);
                        if (a) blend_px(row + xx * bpp, type, l, a);
                    }
                }
                x += g_glyphs[g].adv4 / 4.0f * scale;
            } else if (*p == ' ') {
                x += g_em * 0.3f * scale;
            }
        }
        if (!*p) break;
        line = p + 1;
        base += lineh;
    }
}

static int WINAPI hk_BinkCopyToBuffer(void *bink, void *dest, int pitch, uint32_t height, uint32_t x, uint32_t y,
                                      uint32_t flags)
{
    const CUE *c = NULL;
    if (bink && bink == g_mv_bink && g_mv_set >= 0) {
        const uint32_t *b = (const uint32_t *)bink;
        uint32_t frame = b[3], rate = b[5], div = b[6];
        if (rate && frame) c = find_cue(g_mv_set, (int)((uint64_t)(frame - 1) * div * 1000 / rate));
        /* 字幕を描いたフレームの跡が残らないよう、字幕つきのムービーは毎回全体を写す */
        flags |= 0x80000000u; /* BINKCOPYALL */
    }
    int r = g_BinkCopyToBuffer(bink, dest, pitch, height, x, y, flags);
    if (c && c->text && dest && x == 0 && y == 0) {
        const uint32_t *b = (const uint32_t *)bink;
        int w = (int)b[0], h = (int)b[1];
        if (h > (int)height) h = (int)height;
        draw_movie_sub((uint8_t *)dest, pitch, w, h, (int)(flags & 15), c->text);
    }
    return r;
}

static void init_subs(void)
{
    if (!cfg_subs && !cfg_subs_movie) return;
    if (!load_subs()) return;
    QueryPerformanceFrequency(&g_qpf);
    if (cfg_subs && thunk_target(TH_CDPLAY) == 0x493760 && thunk_target(TH_DRAWGAMEINFO) == 0x439c50 &&
        !memcmp(XA_NAMES[0], "xa1_TL_10B.wav", 15)) {
        set_thunk(TH_CDPLAY, (void *)hk_CDPlay);
        set_thunk(TH_DRAWGAMEINFO, (void *)hk_DrawGameInfo);
    }
    if (cfg_subs_movie) {
        g_BinkOpen = *(binkopen_t *)IAT_BINKOPEN;
        g_BinkCopyToBuffer = *(binkcopy_t *)IAT_BINKCOPY;
        if (g_BinkOpen && g_BinkCopyToBuffer &&
            g_BinkOpen == (binkopen_t)GetProcAddress(GetModuleHandleW(L"binkw32.dll"), "_BinkOpen@8") &&
            g_BinkCopyToBuffer == (binkcopy_t)GetProcAddress(GetModuleHandleW(L"binkw32.dll"), "_BinkCopyToBuffer@28")) {
            void *f1 = (void *)hk_BinkOpen, *f2 = (void *)hk_BinkCopyToBuffer;
            patch_bytes(IAT_BINKOPEN, &f1, 4);
            patch_bytes(IAT_BINKCOPY, &f2, 4);
        } else {
            jlog("binkw32.dll の関数が見つからないため、ムービーの字幕を出しません");
        }
    }
}
