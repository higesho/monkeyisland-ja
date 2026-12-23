/* 文字の幅・行分け・描画
 *  fonts.bin: 元の字形の高さ（27, 30, 23, 36）ごとに、日本語の字形（1 ドット 1 ビット）を持つ。縁は描くときに付ける
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "cmjp.h"
#include "kinsoku.h"

typedef struct { uint16_t w, h, top, stride; uint8_t body, edge, shape, space; } Cls;    /* shape: 0=縁なし 1=まわり 2=右下 */
static uint8_t *g_font; static Cls *g_cls; static uint8_t *g_adv[5], *g_bits[5];    /* 4=ScummVM のメニュー用 */
static int g_on, g_raw;

#define U8(p, o) (*(uint8_t *)((char *)(p) + (o)))
#define U16(p, o) (*(uint16_t *)((char *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((char *)(p) + (o)))
#define S32(p, o) (*(int32_t *)((char *)(p) + (o)))
#define PTR(p, o) (*(void **)((char *)(p) + (o)))
#define cw(nut, c) U16(nut, 0x30 + (uint8_t)(c) * 12)
#define ch(nut, c) U16(nut, 0x32 + (uint8_t)(c) * 12)

static int cls(void *nut) { int h = ch(nut, 'A'); return h == 27 ? 0 : h == 23 ? 2 : h == 36 ? 3 : 1; }
static int rawbyte(const uint8_t *p) { return 0x80 + (p[0] - 0xa9) * 94 + p[1] - 0xa1; }
static int glyph(const uint8_t *p) { return (p[0] - 0xa1) * 94 + p[1] - 0xa1; }
static int jw(void *nut, const uint8_t *p) { return RAWCODE(p[0]) ? cw(nut, rawbyte(p)) : g_adv[cls(nut)][glyph(p)]; }

/* 1 字の長さと幅。制御の並び（0xFF …）は幅 0 */
static int tok(void *nut, const uint8_t *p, int *w)
{
    if (*p == 0xff) { *w = 0; return !p[1] ? 1 : (p[1] == 1 || p[1] == 2 || p[1] == 3 || p[1] == 8) ? 2 : 4; }
    if (JP2(p)) { *w = jw(nut, p); return 2; }
    *w = *p == '@' || *p == 0x0b ? 0 : cw(nut, *p); return 1;
}
static int in_set(const uint8_t *p, const char *t) { for (; *t; t += 2) if (p[0] == (uint8_t)t[0] && p[1] == (uint8_t)t[1]) return 1; return 0; }
static int no_head(const uint8_t *p) { return JP2(p) ? in_set(p, K_HEAD) : *p && strchr("!?,.:;)]}%", *p) != 0; }
static int no_tail(const uint8_t *p) { return JP2(p) ? in_set(p, K_TAIL) : *p && strchr("([{", *p) != 0; }
static int has_jp(const uint8_t *s) { for (; *s; s++) if (JP2(s)) return 1; return 0; }
static int is_nl(const uint8_t *p) { return *p == '\n' || *p == '\r' || (*p == 0xff && (p[1] == 1 || p[1] == 2 || p[1] == 3)); }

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
static const uint8_t *line(void *nut, const uint8_t *s, int W, const uint8_t **end, int *lw)
{
    const uint8_t *p, *prev = 0, *brk = 0, *any = 0, *e; int t = 0, w = 0, n, a, k, sc, best = 0x7fffffff, wb = 0, wa = 0, tg;
    for (p = s; *p && !is_nl(p); p += k) { k = tok(nut, p, &a); t += a; }
    if (t <= W || W <= 0) { *end = p; *lw = t; if (!*p) return p; if (*p == '\r' && p[1] == '\n') p++; return p + (*p == 0xff ? 2 : 1); }
    n = t / W + 1; tg = t / n;
    for (p = s; *p && !is_nl(p) && w <= W; p += k) {
        k = tok(nut, p, &a);
        if (*p == 0xff) continue;
        if (prev && !no_head(p) && !no_tail(prev) && (k == 2 || JP2(prev) || (*prev == ' ' && *p != ' '))) {
            any = p; wa = w; sc = joint(prev, p); sc = abs(w - tg) - (sc == 3 ? tg * 2 / 5 : sc * tg / 8);
            if (t - w <= (n - 1) * W && sc < best) { best = sc; brk = p; wb = w; }
        }
        if (w + a > W && !any) { any = p; wa = w; }
        w += a; prev = p;
    }
    if (!brk) { brk = any; wb = wa; }
    for (e = brk; e > s && e[-1] == ' '; e--) wb -= cw(nut, ' ');
    if (e - s >= 2 && e[-1] == 0xa1 && e[-2] == 0xa1) { e -= 2; wb -= jw(nut, e); }
    if (e == s) { e = brk; }
    *end = e; *lw = wb; if (brk[0] == 0xa1 && brk[1] == 0xa1) brk += 2; return brk;
}

/* ---- ゲーム画面の文字（CharsetRenderer） ---- */
#define NUT(t) PTR(t, 0x44)
typedef void(__fastcall *CJK_t)(void *, int); static CJK_t o_cjk;
static void __fastcall h_cjk(void *vm, int d)
{
    o_cjk(vm, d);
    if (U8(vm, 0x79) != 8) return;
    U8(vm, 0xd3fc) = 1; S32(vm, 0xd400) = 20; S32(vm, 0xd404) = 20; g_on = 1; glog("cjk on");
}
typedef int(__fastcall *WIDTH_t)(void *, int, int, const uint8_t *); static WIDTH_t o_width;
static int __fastcall h_width(void *t, int d, int arg, const uint8_t *s)
{
    int w = 1, a;
    if (!g_on || !has_jp(s)) return o_width(t, d, arg, s);
    while (*s && !is_nl(s)) { s += tok(NUT(t), s, &a); w += a; }
    return w;
}
typedef void(__fastcall *BREAK_t)(void *, int, int, uint8_t *, int, int); static BREAK_t o_break;
static void __fastcall h_break(void *t, int d, int arg, uint8_t *str, int pos, int W)
{
    uint8_t out[1024], *o = out; const uint8_t *s = str + pos, *n, *e; int w;
    if (!g_on || !has_jp(s) || strlen((const char *)s) > 480) { o_break(t, d, arg, str, pos, W); return; }
    while (*s) {
        n = line(NUT(t), s, W, &e, &w);
        memcpy(o, s, e - s); o += e - s;
        if (is_nl(e)) { memcpy(o, e, n - e); o += n - e; if (*e == 0xff && e[1] != 1) { strcpy((char *)o, (const char *)n); o += strlen((char *)o); break; } }
        else if (*n) *o++ = 0x0d;
        s = n;
    }
    *o = 0; memcpy(str + pos, out, o - out + 1);
}
typedef void(__fastcall *PRINT_t)(void *, int, int, int); static PRINT_t o_print;
static void __fastcall h_print(void *t, int d, int c, int mask)
{
    if (g_on && c > 0xff) {
        uint8_t p[3]; p[0] = (uint8_t)c; p[1] = (uint8_t)(c >> 8); p[2] = 0;
        if (JP2(p)) {
            if (RAWCODE(p[0])) { g_raw = 1; o_print(t, d, rawbyte(p), mask); g_raw = 0; return; }
            S32(PTR(t, 0x28), 0xd404) = jw(NUT(t), p);
        }
    }
    o_print(t, d, c, mask);
}
typedef int(__fastcall *NW_t)(void *, int, int); static NW_t o_nw, o_nh;
static int __fastcall h_nw(void *n, int d, int c)
{
    if (!g_on || (uint8_t)c < 0x80) return o_nw(n, d, c);
    return g_raw ? cw(n, c) : g_cls[cls(n)].w / 2;
}
static int __fastcall h_nh(void *n, int d, int c) { return g_on && (uint8_t)c >= 0x80 ? ch(n, 'A') : o_nh(n, d, c); }

/* 1 字を描く。mode 0=ゲーム画面（1→指定色） 1=動画（色の決まりは SmushFont::drawChar と同じ） 2=動画・色をそのまま 3=動画・旧式 */
static uint8_t conv(int v, int color, int mode)
{
    if (mode == 0) return (uint8_t)(v == 1 ? color : v);
    if (mode == 2) return (uint8_t)v;
    if (mode == 3) return (uint8_t)(v == 1 ? color : 0);
    if ((int8_t)v == -color) return 0xff;
    return (uint8_t)(v == 225 ? 0 : v);
}
static void put(uint8_t *px, int pitch, int W, int H, int x, int y, int k, const uint8_t *code, int color, int mode)
{
    const Cls *f = &g_cls[k]; const uint8_t *b = g_bits[k] + glyph(code) * f->stride * f->h; int i, j, z;
    static const int8_t nb[2][5][2] = { { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { 1, 1 } }, { { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 } } };
    uint8_t body = conv(f->body, color, mode), edge = conv(f->edge, color, mode);
#define BIT(i, j) (b[(j) * f->stride + ((i) >> 3)] >> (7 - ((i) & 7)) & 1)
#define DOT(X, Y, V) if ((X) >= 0 && (X) < W && (Y) >= 0 && (Y) < H) px[(Y) * pitch + (X)] = V
    y += f->top;
    if (f->shape) for (j = 0; j < f->h; j++) for (i = 0; i < f->w; i++) if (BIT(i, j)) for (z = 0; z < (f->shape == 1 ? 5 : 1); z++) { int X = x + i + nb[f->shape - 1][z][0], Y = y + j + nb[f->shape - 1][z][1]; DOT(X, Y, edge); }
    for (j = 0; j < f->h; j++) for (i = 0; i < f->w; i++) if (BIT(i, j)) { DOT(x + i, y + j, body); }
}
typedef void(__fastcall *NDRAW_t)(void *, int, void *, int, int, int, int); static NDRAW_t o_ndraw;
static void __fastcall h_ndraw(void *n, int d, void *sf, int c, int x, int y, int color)
{
    uint8_t p[2]; p[0] = (uint8_t)c; p[1] = (uint8_t)(c >> 8);
    if (!g_on || !JP2(p)) return;
    put((uint8_t *)PTR(sf, 8), S16(sf, 4), S16(sf, 0), S16(sf, 2), x, y, cls(n), p, color & 255, 0);
}

/* ---- 動画の文字（SmushFont） ---- */
typedef int(__fastcall *SCHAR_t)(void *, int, uint8_t *, int, int, int, int);
static void sline(void *f, const uint8_t *s, int n, uint8_t *buf, int W, int H, int x, int y)
{
    const uint8_t *e = s + n; int a, k, mode = U8(f, 0xc33) ? 2 : U8(f, 0xc32) ? 1 : 3, c = S16(f, 0xc30);
    if (x < 0) x = 0;
    if (c == -1) c = 1;
    for (; s < e; s += k) {
        k = tok(f, s, &a);
        if (k == 2 && !RAWCODE(*s)) { if (*s != 0xff) put(buf, W, W, H, x, y, cls(f), s, c, mode); }
        else if (k == 1 || k == 2) {
            int b = k == 2 ? rawbyte(s) : *s;
            if (a && x + a <= W && y >= 0 && y + ch(f, b) <= H) ((SCHAR_t)g_addr[S_SCHAR])(f, 0, buf, W, x, y, b);
        }
        x += a;
    }
#ifdef CMJP_TEST
    { char u[1024]; int m = n > 1000 ? 1000 : n; memcpy(u, e - n, m); u[m] = 0; test_rec("S", u); }
#endif
}
static int sheight(void *f, const uint8_t *s, const uint8_t *e) { return s < e ? ch(f, 'A') : 0; }
static void __fastcall h_sstr(void *f, int d, const char *str, uint8_t *buf, int W, int H, int x, int y, int center)
{
    uint8_t t[2048]; const uint8_t *s = t, *e, *n; int w; (void)d;
    code_norm((const uint8_t *)str, t, sizeof t);
    while (*s) { n = line(f, s, 0x7fffffff, &e, &w); sline(f, s, (int)(e - s), buf, W, H, (uint8_t)center ? x - w / 2 : x, y); y += e > s ? sheight(f, s, e) : 0; s = n; }
}
static void __fastcall h_swrap(void *f, int d, const char *str, uint8_t *buf, int W, int H, int x, int y, int left, int right, int center)
{
    uint8_t t[2048]; const uint8_t *s = t, *e, *n, *ls[40]; int w, nl = 0, mw = 0, i, lw[40], ln[40], R = right - left, h = 0; (void)d;
    code_norm((const uint8_t *)str, t, sizeof t);
    while (*s && nl < 40) {
        n = line(f, s, R, &e, &w); ls[nl] = s; lw[nl] = w; ln[nl++] = (int)(e - s); if (w > mw) mw = w; h += sheight(f, s, e);
        s = n;
    }
    if (y > H - h) y = H - h;
    if ((uint8_t)center) {
        mw = (mw + 1) / 2; x = left + R / 2; if (x < left + mw) x = left + mw; if (x > right - mw) x = right - mw;
        for (i = 0; i < nl; i++) { sline(f, ls[i], ln[i], buf, W, H, x - lw[i] / 2, y); y += ln[i] ? ch(f, 'A') : 0; }
    } else {
        if (x > W - mw) x = W - mw;
        for (i = 0; i < nl; i++) { sline(f, ls[i], ln[i], buf, W, H, x, y); y += ln[i] ? ch(f, 'A') : 0; }
    }
}

/* ---- 選択肢（drawVerb）: 1 行に入らないときは、折る所に半角の空白を入れる。元の処理がそこで 2 行に分ける ---- */
static uint8_t *g_vs; static void *g_vvm;
typedef void(__fastcall *VERB_t)(void *, int, int, int); static VERB_t o_verb;
static void __fastcall h_verb(void *vm, int d, int verb, int mode)
{
    g_vs = verb ? (uint8_t *)PTR(vm, 0x60) + verb * 0x22 : 0; g_vvm = vm;
    o_verb(vm, d, verb, mode); g_vs = 0;
}
int verb_split(uint8_t *s, int n, int cap)
{
    void *cr, *nut; const uint8_t *e, *q; int w, W, i; uint8_t *vs = g_vs;
    if (!vs) return n;
    g_vs = 0;                       /* 1 回だけ */
    if (!g_on || !has_jp(s) || n + 2 > cap) return n;
    cr = PTR(g_vvm, 0xd044); nut = PTR(cr, 0x30 + vs[0x17] * 4); if (!nut) return n;
    W = S32(g_vvm, 0x6910) - S16(vs, 2);
    for (w = 1, q = s; *q; ) { int a; q += tok(nut, q, &a); w += a; }
    if (w <= W) return n;
    q = line(nut, s, W - 2 - cw(nut, ' '), &e, &w);
    if (!*q || q == s) return n;
    i = (int)(q - s); if (s[i - 1] == ' ') return n;
    memmove(s + i + 1, s + i, n - i + 1); s[i] = ' '; return n + 1;
}

/* 半角の英数字・記号を全角の区点に直す（詰め幅の字形なので見た目は半角と変わらない） */
static const uint8_t *half(const uint8_t *p)
{
    static uint8_t r[2]; int c = *p; static const char m[] = " \xa1\xa1!\xa1\xaa(\xa1\xca)\xa1\xcb,\xa1\xa4-\xa1\xdd.\xa1\xa5/\xa1\xbf:\xa1\xa7?\xa1\xa9%\xa1\xf3+\xa1\xdc*\xa1\xf6"; const char *q;
    if (isalnum(c)) { r[0] = 0xa3; r[1] = (uint8_t)(c + 0x80); return r; }
    for (q = m; *q; q += 3) if (*q == c) { r[0] = (uint8_t)q[1]; r[1] = (uint8_t)q[2]; return r; }
    r[0] = r[1] = 0xa1; return r;
}
/* ScummVM の窓の 1 行。align: 0/1=左 2=中央 3=右（Graphics::TextAlign） */
void menu_text(uint8_t *px, int pitch, int W, int H, int bpp, int x, int y, int w, int fh, const uint8_t *s, uint32_t color, int align)
{
    const Cls *f = &g_cls[4]; const uint8_t *p, *b; int t = 0, i, j, a, r = x + w;
#define ADV(p) (JP2(p) ? g_adv[4][glyph(p)] : g_adv[4][glyph(half(p))])
    for (p = s; *p; p += JP2(p) ? 2 : 1) t += ADV(p);
    if (align == 2) x += (w - t) / 2; else if (align == 3) x += w - t;
    y += (fh - f->h) / 2;
    for (p = s; *p; p += JP2(p) ? 2 : 1, x += a) {
        const uint8_t *q = JP2(p) ? p : half(p);
        a = ADV(p); b = g_bits[4] + glyph(q) * f->stride * f->h; if (x + a > r + 2) break;
        for (j = 0; j < f->h; j++) for (i = 0; i < f->w; i++) if (BIT(i, j)) {
            int X = x + i, Y = y + j; if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
            if (bpp == 2) *(uint16_t *)(px + Y * pitch + X * 2) = (uint16_t)color; else *(uint32_t *)(px + Y * pitch + X * 4) = color;
        }
    }
}

/* ---- 絵に描かれた文字: 背景の帯（8 ドット幅）を描いた直後に、元の絵との XOR を当てる。images.bin がなければ元の絵のまま ---- */
static uint8_t *g_img;
typedef int(__fastcall *STRIP_t)(void *, int, uint8_t *, void *, int, int, int, int, int, const uint8_t *); static STRIP_t o_strip;
static int __fastcall h_strip(void *g, int d, uint8_t *dst, void *vs, int x, int y, int w, int h, int n, const uint8_t *sm)
{
    int r = o_strip(g, d, dst, vs, x, y, w, h, n, sm), i, j; uint32_t a, b, *e;
    if (!g_on || h < 480 || n < 0 || n >= 80 || memcmp(sm, "SMAP", 4)) return r;
    a = _byteswap_ulong(*(uint32_t *)(sm + 4)); b = _byteswap_ulong(*(uint32_t *)(sm + 12));
    for (i = 0, e = (uint32_t *)(g_img + 8); i < *(int *)(g_img + 4); i++, e += 82) if (e[0] == a && e[1] == b) {
        const uint8_t *q = g_img + e[2 + n];
        if (e[2 + n]) for (j = 0; j < 480; j++, dst += U16(vs, 4), q += 8) { *(uint32_t *)dst ^= *(uint32_t *)q; *(uint32_t *)(dst + 4) ^= *(uint32_t *)(q + 4); }
        break;
    }
    return r;
}

int draw_init(void)
{
    DWORD n; int k; uint8_t *p; g_font = read_file("fonts.bin", &n);
    if (!g_font || n < 64 || memcmp(g_font, "CMF1", 4)) return 0;
    g_cls = (Cls *)(g_font + 4); p = g_font + 4 + sizeof(Cls) * 5;
    for (k = 0; k < 5; k++) { g_adv[k] = p; p += 94 * 94; g_bits[k] = p; p += 94 * 94 * g_cls[k].stride * g_cls[k].h; }
    if (p != g_font + n) return 0;
    if ((g_img = read_file("images.bin", &n)) && n > 8 && !memcmp(g_img, "CMI1", 4)) hook(S_STRIP, h_strip, (void **)&o_strip);
    return hook(S_CJK, h_cjk, (void **)&o_cjk) && hook(S_WIDTH, h_width, (void **)&o_width) && hook(S_BREAK, h_break, (void **)&o_break)
        && hook(S_PRINT, h_print, (void **)&o_print) && hook(S_NW, h_nw, (void **)&o_nw) && hook(S_NH, h_nh, (void **)&o_nh)
        && hook(S_NDRAW, h_ndraw, (void **)&o_ndraw) && hook(S_SSTR, h_sstr, 0) && hook(S_SWRAP, h_swrap, 0) && hook(S_VERB, h_verb, (void **)&o_verb);
}
