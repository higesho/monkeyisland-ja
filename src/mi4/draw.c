/* 文字の幅・行分け・字形
 *  fonts.bin: 大きさごとの日本語の字形（1 ドット 2 ビット）。縁と影は、頁の絵を作るときに付ける
 *  頁は元の字形と同じ 256x256。使う字の多い順に並べてあり、要る頁だけを作る
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "emjp.h"
#include "kinsoku.h"

#define U8(p, o) (*(uint8_t *)((char *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((char *)(p) + (o)))
#define S32(p, o) (*(int32_t *)((char *)(p) + (o)))
#define F32(p, o) (*(float *)((char *)(p) + (o)))
#define PTR(p, o) (*(void **)((char *)(p) + (o)))
#define VT(p, o) (*(void **)(*(char **)(p) + (o)))

typedef struct { uint16_t w, h, size, stride; } Sz;
static uint8_t *g_font; static const uint16_t *g_order; static const Sz *g_sz[8]; static const uint8_t *g_adv[8], *g_bits[8];
/* 元の字形（行の高さで見分ける）ごとの、日本語の字形・縁（1=まわり）・影の長さ・上下のずれ */
static const struct { int16_t lh; uint8_t sz, edge, sh; int8_t dy; } g_cls[] = {
    { 31, 3, 0, 1, 0 }, { 19, 3, 0, 0, 0 }, { 21, 0, 1, 0, 0 }, { 20, 0, 0, 1, 0 }, { 59, 7, 0, 2, 0 }, { 38, 5, 0, 0, 0 }, { 13, 0, 0, 0, 0 },
    { 26, 4, 1, 1, 0 }, { 28, 3, 1, 1, 0 }, { 91, 2, 0, 3, 0 }, { 37, 1, 0, 2, 0 }, { 45, 6, 0, 2, 0 }, { 57, 7, 0, 0, 0 }, { 35, 4, 0, 0, 0 }, { 43, 6, 0, 0, 0 }, { -999, 4, 1, 0, 0 } };
#define C35 13
#define C35L 15   /* 行の高さ 35 の字形で、明るい色の文のとき（紙の上の白い説明文）。縁を付ける */
static int g_light;
#define NCLS (sizeof g_cls / sizeof *g_cls)
/* 行の高さが 21 と 26 の字形は 2 つずつある（treb13bs・kino14s）。大文字の下端（+0x34）で分ける */
static int cls(void *font)
{
    int lh = S32(font, 0x30), i, b = 7, d = 999;
    for (i = 0; i < (int)NCLS; i++) { int e = abs(g_cls[i].lh - lh); if (e < d) { d = e; b = i; } }
    if (lh == 21 && S32(font, 0x34) == 17) b = 10; else if (lh == 26 && S32(font, 0x34) == 17) b = 0;
    return b;
}
static void *tfont(void *tx) { char *r = (char *)PTR(tx, 0x34); return r ? PTR(tx, 0x38) : 0; }
static int rawbyte(const uint8_t *p) { return 0x80 + (p[0] - 0xa9) * 94 + p[1] - 0xa1; }
static int glyph(const uint8_t *p) { return (p[0] - 0xa1) * 94 + p[1] - 0xa1; }
typedef int(__fastcall *CW_t)(void *, int, int); static CW_t o_cw;
static int cw(void *tx, int c) { return o_cw(tx, 0, c); }
static int jw(void *tx, const uint8_t *p)
{
    void *f; if (RAWCODE(p[0])) return cw(tx, rawbyte(p));
    f = tfont(tx); return f ? (int)(g_adv[g_cls[cls(f)].sz][glyph(p)] * F32(tx, 0x6c)) : 0;
}
static int tok(void *tx, const uint8_t *p, int *w) { if (JP2(p)) { *w = jw(tx, p); return 2; } *w = cw(tx, *p); return 1; }
static int in_set(const uint8_t *p, const char *t) { for (; *t; t += 2) if (p[0] == (uint8_t)t[0] && p[1] == (uint8_t)t[1]) return 1; return 0; }
static int no_head(const uint8_t *p) { return JP2(p) ? in_set(p, K_HEAD) : *p && strchr("!?,.:;)]}%", *p) != 0; }
static int no_tail(const uint8_t *p) { return JP2(p) ? in_set(p, K_TAIL) : *p && strchr("([{", *p) != 0; }
static int has_jp(const uint8_t *s) { for (; *s; s++) if (JP2(s)) return 1; return 0; }
static int is_nl(const uint8_t *p) { return *p == '\n' || *p == '\r'; }

/* 字の種類: 0=そのほか 1=ひらがな 2=カタカナ 3=漢字 4=英数字 */
static int kind(const uint8_t *p)
{
    if (!JP2(p)) return isalnum(*p) ? 4 : 0;
    return p[0] == 0xa4 ? 1 : p[0] == 0xa5 || (p[0] == 0xa1 && p[1] == 0xbc) ? 2 : p[0] >= 0xb0 ? 3 : p[0] == 0xa3 ? 4 : 0;
}
#define K_PARTICLE "\xa4\xcf\xa4\xac\xa4\xf2\xa4\xcb\xa4\xc7\xa4\xc8\xa4\xe2\xa4\xce\xa4\xd8\xa4\xe4\xa4\xc6\xa4\xbf\xa4\xca\xa4\xa4\xa4\xab\xa4\xeb"   /* はがをにでともへやのてたないかる */
/* p の直前で折るときの良さ。3=句読点のあと 2=助詞などのあと 1=種類の変わり目 0=ふつう -1=語の途中らしい所 */
static int joint(const uint8_t *prev, const uint8_t *p)
{
    int a = kind(prev), b = kind(p);
    if (!JP2(prev)) return *prev == ' ' || strchr("!?.,", *prev) ? 3 : a == b ? -1 : 0;
    if (in_set(prev, "\xa1\xa2\xa1\xa3\xa1\xa9\xa1\xaa\xa1\xc4\xa1\xa1")) return 3;
    if (!a) return in_set(prev, K_HEAD) ? 2 : 0;       /* 閉じ括弧など */
    if (!b) return 2;                                  /* 開き括弧など */
    if (a == 1 && b != 1) return in_set(prev, K_PARTICLE) ? 2 : 0;
    return a == b || b == 1 ? -1 : 1;
}
/* 1 行分を決める。各行の長さをならし、切りのよい所で折る。次の行の始まりを返し、*end に行の終わり、*lw に幅を入れる */
static const uint8_t *line(void *tx, const uint8_t *s, int W, const uint8_t **end, int *lw)
{
    const uint8_t *p, *prev = 0, *brk = 0, *any = 0, *e; int t = 0, w = 0, n, a, k, sc, best = 0x7fffffff, wb = 0, wa = 0, tg;
    for (p = s; *p && !is_nl(p); p += k) { k = tok(tx, p, &a); t += a; }
    if (t <= W || W <= 0) { *end = p; *lw = t; if (!*p) return p; if (*p == '\r' && p[1] == '\n') p++; return p + 1; }
    n = t / W + 1; tg = t / n;
    for (p = s; *p && !is_nl(p) && w <= W; p += k) {
        k = tok(tx, p, &a);
        if (prev && !no_head(p) && !no_tail(prev) && (k == 2 || JP2(prev) || (*prev == ' ' && *p != ' '))) {
            any = p; wa = w; sc = joint(prev, p); sc = abs(w - tg) - (sc == 3 ? tg * 2 / 5 : sc * tg / 8);
            if (t - w <= (n - 1) * W && sc < best) { best = sc; brk = p; wb = w; }
        }
        if (w + a > W && !any) { any = p; wa = w; }
        w += a; prev = p;
    }
    if (!brk) { brk = any; wb = wa; }
    for (e = brk; e > s && e[-1] == ' '; e--) wb -= cw(tx, 32);
    if (e - s >= 2 && e[-1] == 0xa1 && e[-2] == 0xa1) { e -= 2; wb -= jw(tx, e); }
    if (e == s) { e = brk; }
    *end = e; *lw = wb; if (brk[0] == 0xa1 && brk[1] == 0xa1) brk += 2; return brk;
}


typedef int(__fastcall *FETCH_t)(void *, int, const uint8_t **); static FETCH_t o_fetch;
static int __fastcall h_fetch(void *tx, int d, const uint8_t **pp)
{
    const uint8_t *p = *pp;
    g_light = U32(tx, 0x50) + U32(tx, 0x54) + U32(tx, 0x58) > 480;
    if (!JP2(p)) return o_fetch(tx, d, pp);
    *pp = p + 2; return RAWCODE(p[0]) ? rawbyte(p) : p[0] << 8 | p[1];
}
static int __fastcall h_cw(void *tx, int d, int c)
{
    uint8_t p[2]; static uint8_t lead; static void *lt; c &= 0xffff;
    if (c < 0x100) {      /* 文の n 字目までの幅は、ゲームが 1 バイトずつ足して求める。日本語の文では 2 バイト目で 1 字分を返す */
        const uint8_t *s = (const uint8_t *)PTR(tx, 4);
        if (!s || c < 0xa1 || !has_jp(s)) { lead = 0; return o_cw(tx, d, c); }
        if (!lead || lt != tx) { lead = (uint8_t)c; lt = tx; return 0; }
        p[0] = lead; p[1] = (uint8_t)c; lead = 0; return jw(tx, p);
    }
    p[0] = (uint8_t)(c >> 8); p[1] = (uint8_t)c; return jw(tx, p);
}
typedef const uint8_t *(__fastcall *BR_t)(void *, int, const uint8_t *, int *, int *); static BR_t o_break;
static const uint8_t *__fastcall h_break(void *tx, int d, const uint8_t *s, int *pw, int *pn)
{
    const uint8_t *n, *e, *p; int w, k = 0, a = U8(tx, 0x74) & 3, x = S32(tx, 0x3c), W, L = S32(tx, 0x1c), R;
    if (s && s == PTR(tx, 4) && !strcmp((char *)s, "DEFAULT_ACT")) strcpy((char *)s, "\xbc\xe7\xa4\xca\xc1\xe0\xba\xee");   /* 元のゲームが内部の名前のまま出す所: 主な操作 */
    if (!s || !has_jp(s)) return o_break(tx, d, s, pw, pn);
    if (s == PTR(tx, 4)) {
        sentence((uint8_t *)s);
#ifdef EMJP_TEST
        { char u[700]; _snprintf(u, 699, "%d %d,%d w%d h%d f%x lh%d\t%s", (int)(F32(tx, 0x6c) * 100), x, S32(tx, 0x40), S32(tx, 0x24), S32(tx, 0x28), U8(tx, 0x74), tfont(tx) ? S32(tfont(tx), 0x30) : 0, s); u[699] = 0; test_rec("B", u); }
#endif
    }
    if (x == 320 && S32(tx, 0x40) == 468 && U8(tx, 0x74) == 10) { if (pw) *pw = 0; if (pn) *pn = 0; return 0; }   /* 動画の字幕は movie.c が描く */
    R = L + S32(tx, 0x24) - x; W = x - L;
    if (a == 2) W = 2 * min(W, R); else if (a != 1) W = R;
    if (!(U8(tx, 0x74) & 4)) W = 0x7fffffff;
    n = line(tx, s, W, &e, &w);
    for (p = s; p < e; k++) p += JP2(p) ? 2 : 1;
    if (pw) *pw = w; if (pn) *pn = k;
    return *n ? n : 0;
}

/* ---- 字形と頁 ---- */
typedef struct { uint32_t zero; int8_t adv, ox, oy, pad; void **vt; uint32_t w, h; uint8_t gap[0x74 - 0x14]; float u0, v0, u1, v1; uint32_t page; } Gl;   /* 元の字形 1 字と同じ並び */
static uint32_t __fastcall im_w(void *im) { return ((uint32_t *)im)[1]; }
static uint32_t __fastcall im_h(void *im) { return ((uint32_t *)im)[2]; }
static void *g_vt[2] = { im_w, im_h };
static Gl *g_gl[NCLS];
static int cellw(int c) { return g_sz[g_cls[c].sz]->w + 3 + g_cls[c].sh; }
static int cellh(int c) { return g_sz[g_cls[c].sz]->h + 3 + g_cls[c].sh; }
static Gl *__cdecl get_glyph(void *font, int code)
{
    int c = cls(font), k = ((code >> 8) - 0xa1) * 94 + (code & 255) - 0xa1, n, per, col; Gl *g; const Sz *z = g_sz[g_cls[c].sz];
    if (c == C35 && g_light) c = C35L;
    if (!g_gl[c]) g_gl[c] = (Gl *)calloc(8836, sizeof(Gl));
    g = &g_gl[c][k]; if (g->vt) return g;
    n = g_order[k]; if (n >= 8836) n = g_order[(0xa2 - 0xa1) * 94 + 0xae - 0xa1];   /* 無い字は〓 */
    col = 256 / cellw(c); per = col * (256 / cellh(c));
    g->adv = (int8_t)g_adv[g_cls[c].sz][k]; g->ox = -1; g->oy = (int8_t)(-(z->size * 87 + 50) / 100 - 2 + g_cls[c].dy);
    g->w = cellw(c) - 1; g->h = cellh(c) - 1; g->vt = g_vt;
    { int i = n % per, x = i % col * cellw(c), y = i / col * cellh(c); g->u0 = x / 256.f; g->v0 = y / 256.f; g->u1 = (x + g->w) / 256.f; g->v1 = (y + g->h) / 256.f; }
    g->page = 0x1000 + c * 0x100 + n / per;
    return g;
}
/* 1 字を 32 ビット色で描く。縁と影は黒 */
static void put(uint32_t *px, int c, int k)
{
    const Sz *z = g_sz[g_cls[c].sz]; const uint8_t *b = g_bits[g_cls[c].sz] + k * z->stride * z->h; int w = cellw(c) - 1, h = cellh(c) - 1, x, y, i, j, s;
#define V(X, Y) ((X) < 0 || (Y) < 0 || (X) >= z->w || (Y) >= z->h ? 0 : b[(Y) * z->stride + ((X) >> 2)] >> (6 - 2 * ((X) & 3)) & 3)
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int v = V(x - 1, y - 1), e = v, a, l;
        if (g_cls[c].edge) for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) { int q = V(x - 1 + i, y - 1 + j); if (!(i && j) && q && q < 3) q++; if (q > e) e = q; }
        for (s = 1; s <= g_cls[c].sh; s++) { int q = V(x - 1 - s, y - 1 - s); if (g_cls[c].edge && q < V(x - 2 - s, y - 1 - s)) q = V(x - 2 - s, y - 1 - s); if (q > e) e = q; }
        a = v * 85 + (255 - v * 85) * e / 3; l = a ? v * 85 * 255 / a : 0;
        px[y * 256 + x] = (uint32_t)a << 24 | l << 16 | l << 8 | l;
    }
}
static uint32_t g_ctorf, g_setf, g_ctorb, g_dtorb, g_mem;
typedef struct { void *ctx, *vt; int page; void *tex; } Pg;
static Pg g_pg[600]; static int g_npg;
typedef void *(__fastcall *NEW_t)(void *, int, uint32_t, const char *, int); typedef void(__fastcall *DEL_t)(void *, int, void *);
static void *make_page(void *ctx, int page)
{
    int c = (page - 0x1000) >> 8, no = page & 255, col = 256 / cellw(c), per = col * (256 / cellh(c)), k; uint32_t fmt[24] = { 0 }; void *mem = *(void **)g_mem, *bm, *tex; uint32_t *px;
    ((void(__fastcall *)(void *))g_ctorf)(fmt); ((void(__fastcall *)(void *, int, int))g_setf)(fmt, 0, 9);
    bm = ((NEW_t)VT(mem, 0))(mem, 0, 0x6c, "jp", 1); if (!bm) return 0;
    ((void(__fastcall *)(void *, int, int, int, void *, int, int))g_ctorb)(bm, 0, 256, 256, fmt, 0, 0);
    px = ((uint32_t *(__fastcall *)(void *))VT(bm, 0xc))(bm);
    if (px) { memset(px, 0, 256 * 256 * 4); for (k = 0; k < 8836; k++) if (g_order[k] / per == no && g_order[k] < 8836) { int i = g_order[k] % per; put(px + i / col * cellh(c) * 256 + i % col * cellw(c), c, k); } }
    tex = ((void *(__fastcall *)(void *, int, void *))VT(ctx, 0xf0))(ctx, 0, bm);
    if (tex) { U32(tex, 4) = (U32(tex, 4) & ~3u) | 0x84; ((void(__fastcall *)(void *))VT(tex, 4))(tex); }
    ((void(__fastcall *)(void *))g_dtorb)(bm); ((DEL_t)VT(mem, 8))(mem, 0, bm);
    glog("page %x ctx %p tex %p", page, ctx, tex); return tex;
}
typedef void *(__fastcall *PAGE_t)(void *, int, void *, int); static PAGE_t o_page;
static void *__fastcall h_page(void *font, int d, void *ctx, int page)
{
    int i; void *t;
    if (page < 0x1000) return o_page(font, d, ctx, page);
    for (i = 0; i < g_npg; i++) if (g_pg[i].page == page && g_pg[i].ctx == ctx && g_pg[i].vt == *(void **)ctx) return g_pg[i].tex;
    t = make_page(ctx, page);
    if (t) { if (g_npg == 600) g_npg = 0; g_pg[g_npg].ctx = ctx; g_pg[g_npg].vt = *(void **)ctx; g_pg[g_npg].page = page; g_pg[g_npg++].tex = t; }
    return t;
}
static void *o_glyph; static uint32_t g_after;
static __declspec(naked) void h_glyph(void)
{
    __asm {
        cmp eax, 0xff
        ja lb_jp
        jmp dword ptr [o_glyph]
    lb_jp:
        push ecx
        push eax
        push ecx
        call get_glyph
        add esp, 8
        mov edi, eax
        pop ecx
        jmp dword ptr [g_after]
    }
}
/* ---- 動画の字幕（movie.c）で使う ---- */
#define SUBC 7
static int g_ff[16] = { 0 }; static char g_ft[0x80];
int sub_line(const uint8_t *s, int W, const uint8_t **end, int *w, const uint8_t **next)
{
    g_ff[12] = 26; PTR(g_ft, 0x34) = g_ft; PTR(g_ft, 0x38) = g_ff; F32(g_ft, 0x6c) = 1.f;   /* 行の高さ 26 の字形（20 ドット・縁つき） */
    *next = line(g_ft, s, W, end, w); return 1;
}
int sub_text(uint32_t *px, int pw, int ph, int x, int y, const uint8_t *s, const uint8_t *e)
{
    static uint32_t cell[256 * 64]; int i, j, w = cellw(SUBC) - 1, h = cellh(SUBC) - 1;
    for (; s < e; s += 2) {
        put(cell, SUBC, g_order[glyph(s)] < 8836 ? glyph(s) : 0);
        for (j = 0; j < h; j++) for (i = 0; i < w; i++) {
            uint32_t c = cell[j * 256 + i], *d; int a = c >> 24, l = c & 255, X = x - 1 + i, Y = y - 1 + j;
            if (!a || X < 0 || Y < 0 || X >= pw || Y >= ph) continue;
            d = px + Y * pw + X; if (a < (int)(*d >> 24)) continue;
            *d = (uint32_t)a << 24 | (l * 0xe7 / 255) << 16 | (l * 0xc8 / 255) << 8 | (l * 0x8c / 255);
        }
        x += g_adv[g_cls[SUBC].sz][glyph(s)];
    }
    return x;
}
static uint32_t callee(uint32_t a) { return *(uint8_t *)a == 0xe8 ? a + 5 + *(int32_t *)(a + 1) : 0; }
int draw_init(void)
{
    DWORD n; uint8_t *p; int i; uint32_t m = g_addr[S_MKPAGE], g = g_addr[S_GLYPH];
    g_ctorf = callee(m + 0x36); g_setf = callee(m + 0x4a); g_ctorb = callee(m + 0x85); g_dtorb = callee(m + 0x3b6);
    g_mem = *(uint16_t *)(m + 0x4f) == 0x0d8b ? *(uint32_t *)(m + 0x51) : 0;
    glog("parts %x %x %x %x %x", g_ctorf, g_setf, g_ctorb, g_dtorb, g_mem);
    if (!g_ctorf || !g_setf || !g_ctorb || !g_dtorb || !g_mem || *(uint16_t *)(g + 5) != 0x1d7f || *(uint16_t *)(m + 0x2cc) != 0x90ff) return 0;
    g_after = g + 5 + 2 + 0x1d;
    g_font = read_file("fonts.bin", &n); if (!g_font || n < 100000 || memcmp(g_font, "EMF1", 4) || U32(g_font, 4) != 8) return 0;
    g_order = (uint16_t *)(g_font + 8); p = g_font + 8 + 8836 * 2;
    for (i = 0; i < 8; i++) { g_sz[i] = (Sz *)p; g_adv[i] = p + 8; g_bits[i] = p + 8 + 8836; p += 8 + 8836 + 8836 * g_sz[i]->stride * g_sz[i]->h; }
    if (p > g_font + n) return 0;
    return hook(S_FETCH, h_fetch, (void **)&o_fetch) && hook(S_CWIDTH, h_cw, (void **)&o_cw) && hook(S_BREAK, h_break, (void **)&o_break) && hook(S_PAGE, h_page, (void **)&o_page) && hook(S_GLYPH, h_glyph, &o_glyph);
}
