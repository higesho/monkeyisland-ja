/* 日本語の幅・行分け・描画
 *  ゲームの字形表は 1 バイト文字だけなので、2 バイト文字は使う分だけ自前のテクスチャ（アトラス）に描き足し、
 *  ゲームの「矩形を積む」関数に渡す。半角の文字はゲームの字形のまま。
 */
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "mijp.h"
#include "fonts.h"

typedef struct { float w, adv; } Met;
typedef struct { uint8_t pad[16]; float h; const uint16_t *map; uint32_t nmap; const Met *met; } Font;

typedef void(WINAPI *DRAW_t)(Font *, void *, const char *, uint32_t, float, uint32_t, float, float, float, float, float, float);
static void *o_width_p; static DRAW_t o_draw; static void *o_wrap; static void *f_quad_p;
/* 元の幅の関数: edi=字形表, stdcall(出力, 文, 長さ) */
static float *o_width(Font *f, float *res, const char *s, uint32_t n)
{
    __asm {
        push edi
        mov edi, f
        push n
        push s
        push res
        call o_width_p
        pop edi
    }
    return res;
}
/* 矩形を積む: ecx=束, xmm2=上, xmm4=下, stdcall(左, 右, 奥行き, u0, v0, u1, v1, r, g, b, a, 絵) */
static void f_quad(void *batch, float x0, float y0, float x1, float y1, float z, float u0, float v0, float u1, float v1, float r, float g, float b, float a, void *tex)
{
    __asm {
        push tex
        push a
        push b
        push g
        push r
        push v1
        push u1
        push v0
        push u0
        push z
        push x1
        push x0
        movss xmm2, y0
        movss xmm4, y1
        mov ecx, batch
        call f_quad_p
    }
}

int has_jp(const char *s, uint32_t n)
{
    uint32_t i;
    for (i = 0; i + 1 < n && s[i]; i++) if (JP2(s + i)) return 1;
    return 0;
}

/* ---- どの字形の表か（行の高さと A・M・g の送りで見分ける） ---- */
/* 字 c の送り */
static float adv(const Font *f, uint8_t c) { uint32_t g = c < f->nmap ? f->map[c] : 0; return f->met[g].adv; }
static int sum(const Font *f, int a, int b) { float t = 0; for (; a <= b; a++) t += adv(f, (uint8_t)a); return (int)t; }
typedef struct { const Font *f; const FontInfo *i; const void *met; } FC;
static const FontInfo *info(const Font *f)
{
    static FC c[128]; static int n; static FontInfo any[8]; static int nany; int k, A, M, g; const FontInfo *r = 0; FC *e;
    for (k = 0; k < n; k++) if (c[k].f == f && c[k].met == f->met && c[k].i->h == (int)f->h) return c[k].i;
    A = sum(f, 'A', 'Z'); M = sum(f, 'a', 'z'); g = sum(f, '0', '9');
    for (k = 0; k < NFONTS; k++) if (g_fonts[k].h == (int)f->h && g_fonts[k].a == A && g_fonts[k].m == M && g_fonts[k].g == g) { r = &g_fonts[k]; break; }
    glog("font %p h %g sum %d %d %d -> size %d style %d", f, f->h, A, M, g, r ? r->size : -1, r ? r->style : -1);
    if (!r) {          /* 知らない字形: 行の高さから決める */
        FontInfo *a = &any[nany < 8 ? nany++ : 7]; a->h = (short)f->h; a->base = (short)(f->h * 0.79f); a->size = (short)(f->h * 0.85f); a->style = 0; r = a;
    }
    for (k = 0; k < n; k++) if (c[k].f == f) break;
    if (k == n) { if (n < 128) n++; else k = 127; }
    e = &c[k]; e->f = f; e->i = r; e->met = f->met; return r;
}
/* 日本語の字の大きさ（正方形の 1 辺）。欧文の見た目の大きさにそろえる */
static int em(const FontInfo *i) { int e = i->style == 2 ? i->size : (i->size * 24 + 12) / 25; return e < 13 ? 13 : e; }

/* ---- アトラス ---- */
#define PG 1024
typedef struct { long ref; void *res; } Ref;
typedef struct { void *pair[2]; Ref ref; void *res[4]; uint8_t obj[0x80]; IDirect3DTexture9 *tex; int x, y, h; } Page;
static Page *g_pg[48]; static int g_npg;
typedef struct { uint32_t key; short pg, x, y, w, h, ox, oy; } Gl;      /* ox, oy: 正方形の左と基線からのずれ */
#define HN 65536
static Gl *g_hash;
static HDC g_dc; static HFONT g_font[256]; static char g_face[64];

static Page *new_page(void)
{
    IDirect3DDevice9 *dev = *(IDirect3DDevice9 **)g_addr[S_DEV]; Page *p; D3DLOCKED_RECT lr; int y; HRESULT r;
    if (g_npg >= 48 || !dev) return 0;
    p = (Page *)calloc(1, sizeof *p); if (!p) return 0;
    r = IDirect3DDevice9_CreateTexture(dev, PG, PG, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &p->tex, 0);
    glog("page %d tex %p (%x)", g_npg, p->tex, r);
    if (FAILED(r)) { free(p); return 0; }
    if (SUCCEEDED(IDirect3DTexture9_LockRect(p->tex, 0, &lr, 0, 0))) { for (y = 0; y < PG; y++) memset((char *)lr.pBits + y * lr.Pitch, 0, PG * 4); IDirect3DTexture9_UnlockRect(p->tex, 0); }
    /* ゲームが読む形: 参照ブロック[1]→資源、資源[1]→実体、実体+0xc=テクスチャ。数は十分大きくして解放させない */
    p->ref.ref = 0x20000000; p->ref.res = p->res; p->pair[0] = &p->ref; p->pair[1] = p->res; p->res[1] = p->obj; *(IDirect3DTexture9 **)(p->obj + 0xc) = p->tex;
    p->x = p->y = 1; g_pg[g_npg++] = p;
    return p;
}

static HFONT font_of(int e)
{
    if (!g_dc) g_dc = CreateCompatibleDC(0);
    if (e > 255) e = 255;
    if (!g_font[e]) {
        LOGFONTW f = { 0 }; f.lfHeight = -e; f.lfCharSet = SHIFTJIS_CHARSET; f.lfOutPrecision = OUT_TT_PRECIS; f.lfQuality = ANTIALIASED_QUALITY; wcscpy(f.lfFaceName, FACE); g_font[e] = CreateFontIndirectW(&f);
    }
    return g_font[e];
}
/* 送り（書体の値。全角空白は少し詰める） */
static float jadv(const FontInfo *fi, const char *c)
{
    static uint8_t *t[256]; int e = em(fi), k = ((uint8_t)c[0] - 0xa1) * 94 + (uint8_t)c[1] - 0xa1, st = fi->style == 2 ? 1 : 0; GLYPHMETRICS gm; static const MAT2 m = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } }; wchar_t u[3];
    if (!t[e]) t[e] = (uint8_t *)calloc(1, 94 * 94 + 94);
    if (!t[e]) return (float)e;
    if (!t[e][k]) {
        if (!MultiByteToWideChar(20932, 0, c, 2, u, 2)) u[0] = 0x3013;
        SelectObject(g_dc ? g_dc : (font_of(e), g_dc), font_of(e));
        t[e][k] = (uint8_t)(k == 0 ? e * 6 / 10 : GetGlyphOutlineW(g_dc, u[0], GGO_METRICS, &gm, 0, 0, &m) == GDI_ERROR ? e : gm.gmCellIncX);
    }
    return (float)(t[e][k] + st);
}
/* 1 字を描く。縁取り（style 2）は白い字の周りに黒を敷いた絵、太字（1）は横に少し太らせる */
static Gl *glyph(const FontInfo *fi, const uint8_t *c)
{
    int e = em(fi), st = fi->style, pad = st == 2 ? 2 : 1, w, h, x, y, dx, dy; uint32_t k = (st << 24) | (e << 16) | (c[0] << 8) | c[1], i = (k * 2654435761u) >> 16;
    GLYPHMETRICS gm; static const MAT2 m = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } }; wchar_t u[3]; DWORD n; uint8_t *b, *a, *o; Page *p; Gl *g; D3DLOCKED_RECT lr; RECT rc; int stride;
    if (!g_hash) { g_hash = (Gl *)calloc(HN, sizeof(Gl)); if (!g_hash) return 0; }
    for (;; i = (i + 1) & (HN - 1)) { if (g_hash[i].key == k) return &g_hash[i]; if (!g_hash[i].key) break; }
    if (!MultiByteToWideChar(20932, 0, (const char *)c, 2, u, 2)) u[0] = 0x3013;
    SelectObject(g_dc ? g_dc : (font_of(e), g_dc), font_of(e));
    n = GetGlyphOutlineW(g_dc, u[0], GGO_GRAY8_BITMAP, &gm, 0, 0, &m);
    g = &g_hash[i];
    if (n == GDI_ERROR) { glog("glyph %04x size %d failed", u[0], e); return 0; }
    if (!n) { g->key = k; g->pg = -1; return g; }
    b = (uint8_t *)malloc(n); GetGlyphOutlineW(g_dc, u[0], GGO_GRAY8_BITMAP, &gm, n, b, &m);
    stride = (gm.gmBlackBoxX + 3) & ~3; w = gm.gmBlackBoxX + pad * 2; h = gm.gmBlackBoxY + pad * 2;
    a = (uint8_t *)calloc(1, w * h); o = (uint8_t *)calloc(1, w * h);
    for (y = 0; y < (int)gm.gmBlackBoxY; y++) for (x = 0; x < (int)gm.gmBlackBoxX; x++) { int v = b[y * stride + x] * 255 / 64; a[(y + pad) * w + x + pad] = (uint8_t)(v > 255 ? 255 : v); }
    free(b);
    if (st) { int t = st == 2 ? 150 : e < 30 ? 140 : 255; for (y = 0; y < h; y++) for (x = w - 1; x > 0; x--) { int v = a[y * w + x - 1] * t / 255; if (v > a[y * w + x]) a[y * w + x] = (uint8_t)v; } }
    if (st == 2) for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int best = 0;
        for (dy = -2; dy <= 2; dy++) for (dx = -2; dx <= 2; dx++) {
            static const int wt[9] = { 256, 256, 235, 0, 110, 50, 0, 0, 0 }; int d = dx * dx + dy * dy, v;
            if (x + dx < 0 || y + dy < 0 || x + dx >= w || y + dy >= h || d > 5) continue;
            v = a[(y + dy) * w + x + dx] * wt[d] >> 8; if (v > best) best = v;
        }
        o[y * w + x] = (uint8_t)best;
    }
    for (x = 0, p = 0; x < g_npg; x++) {
        Page *q = g_pg[x];
        if (q->x + w + 1 > PG && q->y + q->h + 1 + h < PG) { q->x = 1; q->y += q->h + 1; q->h = 0; }
        if (q->x + w + 1 <= PG && q->y + h + 1 <= PG) { p = q; break; }
    }
    if (!p) { p = new_page(); x = g_npg - 1; }
    if (!p) { free(a); free(o); return 0; }
    rc.left = p->x; rc.top = p->y; rc.right = p->x + w; rc.bottom = p->y + h;
    if (SUCCEEDED(IDirect3DTexture9_LockRect(p->tex, 0, &lr, &rc, 0))) {
        for (y = 0; y < h; y++) { uint32_t *d = (uint32_t *)((char *)lr.pBits + y * lr.Pitch);
            for (dx = 0; dx < w; dx++) { int v = a[y * w + dx], q = o[y * w + dx];
                if (st == 2) { int al = v + q * (255 - v) / 255, c8 = al ? v * 255 / al : 0; d[dx] = ((uint32_t)al << 24) | (c8 * 0x10101); }
                else d[dx] = ((uint32_t)v << 24) | 0xffffff; } }
        IDirect3DTexture9_UnlockRect(p->tex, 0);
    }
    free(a); free(o);
    g->key = k; g->pg = (short)x; g->x = (short)p->x; g->y = (short)p->y; g->w = (short)w; g->h = (short)h;
    g->ox = (short)(gm.gmptGlyphOrigin.x - pad); g->oy = (short)(-gm.gmptGlyphOrigin.y - pad);
    p->x += w + 1; if (h > p->h) p->h = h;
    return g;
}

/* 文の全体が渡されたときだけ、表を通らない英文を訳に替える */
static const char *whole(const char *s, uint32_t n) { return s && n && !s[n] && strlen(s) == n ? late(s) : s; }

/* ---- 幅 ---- */
static float run_w(Font *f, const FontInfo *fi, const char *s, uint32_t n)
{
    float w = 0; uint32_t i;
    for (i = 0; i < n; ) { if (i + 1 < n && JP2(s + i)) { w += jadv(fi, s + i); i += 2; } else { w += adv(f, (uint8_t)s[i]); i++; } }
    return w;
}
static float *WINAPI c_width(Font *f, float *out, const char *s, uint32_t n)
{
    const FontInfo *fi; float w = 0, h; uint32_t i, b = 0;
    { const char *q = whole(s, n); if (q != s) { s = q; n = strlen(q); } }
    if (!f || !s || !has_jp(s, n)) return o_width(f, out, s, n);
    fi = info(f); h = f->h;
    for (i = 0; i <= n; i++) {
        if (i < n && JP2(s + i) && i + 1 < n) { i++; continue; }
        if (i == n || s[i] == '\n') { float v = run_w(f, fi, s + b, (i > n ? n : i) - b); if (v > w) w = v; b = i + 1; if (i < n) h += f->h; }
    }
    if (b < n && b) { float v = run_w(f, fi, s + b, n - b); if (v > w) w = v; }
    out[0] = w; out[1] = h; return out;
}

/* ---- 1 続きの描画 ---- */
static void WINAPI c_draw(Font *f, void *batch, const char *s, uint32_t n, float z, uint32_t fl, float x, float y, float r, float g, float b, float a)
{
    const FontInfo *fi; float x0 = x; uint32_t i = 0;
    { const char *q = whole(s, n); if (q != s) { s = q; n = strlen(q); } }
    test_line("D", s, n);
    if (!f || !s || !has_jp(s, n)) { o_draw(f, batch, s, n, z, fl, x, y, r, g, b, a); return; }
    fi = info(f);
    while (i < n && s[i]) {
        if (s[i] == '\n') { x = x0; y += f->h; i++; continue; }
        if (i + 1 < n && JP2(s + i)) {
            Gl *q = glyph(fi, (const uint8_t *)s + i);
            if (q && q->pg >= 0) {
                Page *p = g_pg[q->pg]; float px = floorf(x + .5f) + q->ox, py = floorf(y + .5f) + fi->base + q->oy, u0 = q->x / (float)PG, u1 = (q->x + q->w) / (float)PG, v0 = q->y / (float)PG, v1 = (q->y + q->h) / (float)PG, t;
                if (fl & 2) { t = u0; u0 = u1; u1 = t; } if (fl & 1) { t = v0; v0 = v1; v1 = t; }
                f_quad(batch, px, py, px + q->w, py + q->h, z, u0, v0, u1, v1, r, g, b, a, p->pair);
            }
            x += jadv(fi, s + i); i += 2;
        } else {
            uint32_t k = i; float w;
            while (k < n && s[k] && s[k] != '\n' && !(k + 1 < n && JP2(s + k))) k++;
            w = run_w(f, fi, s + i, k - i);
            o_draw(f, batch, s + i, k - i, z, fl, x, y, r, g, b, a); x += w; i = k;
        }
    }
}

/* ---- 行分け（日本語はどこでも折れる。禁則つき） ---- */
typedef struct { const char *b, *e; float x, y, rest; int line; } Line;
static void push_line(void *arr, Line *l)
{
    void *fn = (void *)g_addr[S_PUSHLINE];
    __asm { pushad
        mov eax, arr
        mov edi, l
        call fn
        popad }
}
static int in_set(const char *p, const char *set) { for (; *set; set += 2) if (p[0] == set[0] && p[1] == set[1]) return 1; return 0; }
/* EUC-JP で書いた行頭禁則・行末禁則 */
#include "kinsoku.h"
static int no_head(const char *p) { return JP2(p) ? in_set(p, K_HEAD) : (*p && strchr("!?),.:;%'\"", *p) != 0); }
static int no_tail(const char *p, int two) { return two ? in_set(p, K_TAIL) : *p == '(' ; }

/* 最後の行に数文字だけ残るとき、行の長さをならすための幅（ならさないときは W） */
static float even(const char *p, const FontInfo *fi, Font *f, float W)
{
    float t = 0, m = 0; int n;
    while (*p && *p != '\n') { float a; int k = JP2(p) ? 2 : 1; a = k == 2 ? jadv(fi, p) : adv(f, (uint8_t)*p); if (a > m) m = a; t += a; p += k; }
    if (t <= W || W <= 0) return W;
    n = (int)(t / W) + 1; if (t - (n - 1) * W > W * .3f) return W;
    t = t / n + m * 3; return t < W ? t : W;
}
static int __cdecl c_wrap(const char *s, void *arr, Font *f, const float *box)
{
    const FontInfo *fi; Line l; float W, M, w = 0, wb = 0; const char *p, *lb, *brk = 0, *prev = 0; int two = 0, line = 0, bad = 0;
    fi = info(f); W = box[5]; l.x = box[1] + box[3]; l.y = box[2] + box[4];
    p = lb = s; M = even(s, fi, f, W);
#define EMIT(E, WD) { l.b = lb; l.e = (E); l.rest = W - (WD); l.line = line++; push_line(arr, &l); }
    while (*p) {
        int k = JP2(p) ? 2 : 1; float a;
        if (*p == '\n') { const char *e = p; EMIT(e, w); p++; lb = p; w = 0; brk = prev = 0; M = even(p, fi, f, W); continue; }
        a = k == 2 ? jadv(fi, p) : adv(f, (uint8_t)*p);
        /* p の直前で折れるか */
        if (prev && !no_head(p) && !no_tail(prev, two)) {
            if (k == 2 || two || (*prev == ' ' && *p != ' ')) { brk = p; wb = w; }
        }
        if (w + a > M && p != lb && *p != ' ') {
            const char *e, *n;
            /* 句読点だけなら枠から半分はみ出させる */
            if (k == 2 && in_set(p, K_HANG) && w + a * .5f <= M + 1) { w += a; prev = p; two = 1; p += k; continue; }
            if (!brk || brk == lb) { if (k == 1) bad = 1; brk = p; wb = w; }
            n = brk; e = brk; while (e > lb && e[-1] == ' ') { e--; wb -= adv(f, ' '); }
            while (e - lb >= 2 && (uint8_t)e[-2] == 0xa1 && (uint8_t)e[-1] == 0xa1) { e -= 2; wb -= jadv(fi, e); }
            EMIT(e, wb);
            lb = n; if (JP2(lb) && (uint8_t)lb[0] == 0xa1 && (uint8_t)lb[1] == 0xa1) lb += 2;
            p = lb; w = 0; brk = prev = 0; continue;
        }
        w += a; prev = p; two = k == 2; p += k;
    }
    if (p > lb) EMIT(p, w);
    return bad;
}
static const char *__cdecl wrap_jp(const char *s) { s = late(s); return s && has_jp(s, 0xffffff) ? s : 0; }
static __declspec(naked) void h_wrap(void)      /* cdecl(結果, 文, 字形, 枠) */
{
    __asm {
        push ecx
        push edx
        push dword ptr [esp + 16]
        call wrap_jp
        add esp, 4
        test eax, eax
        jnz L_ja
        pop edx
        pop ecx
        jmp o_wrap
    L_ja: push dword ptr [esp + 24]
        push dword ptr [esp + 24]
        push dword ptr [esp + 20]
        push eax
        call c_wrap
        add esp, 16
        pop edx
        pop ecx
        ret
    }
}
/* edi=字形表, stdcall(出力, 文, 長さ)。呼び出し元がレジスタの保存を当てにしていても困らないように ecx, edx を残す */
static __declspec(naked) void h_width(void)
{
    __asm {
        push ecx
        push edx
        push dword ptr [esp + 20]
        push dword ptr [esp + 20]
        push dword ptr [esp + 20]
        push edi
        call c_width
        pop edx
        pop ecx
        ret 12
    }
}

int draw_init(void)
{
    char p[MAX_PATH];
    f_quad_p = (void *)g_addr[S_QUAD];
    sprintf(p, "%s%s", g_dir, FONTFILE);
    if (!AddFontResourceExA(p, FR_PRIVATE, 0)) { glog("font missing %s", p); return 0; }
    return hook(S_WIDTH, h_width, &o_width_p) && hook(S_DRAW, c_draw, (void **)&o_draw) && hook(S_WRAP, h_wrap, &o_wrap);
}
