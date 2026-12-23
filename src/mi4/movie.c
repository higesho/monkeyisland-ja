/* 動画の字幕
 *  元のゲームは、窓と OpenGL のときは Windows の文字描画で、全画面のときは自分の字形で、画面の下に 1 行だけ描く。
 *  日本語の文は、動画の 1 コマを写した直後に、同じ字形で 2 行まで描く（450 行目から下の帯は DrawTextA の代わりに描く） */
#include <string.h>
#include <ctype.h>
#pragma comment(lib, "gdi32.lib")
#include "emjp.h"
#define SW 640
#define SH 64
#define SY (480 - SH)
int sub_line(const uint8_t *s, int W, const uint8_t **end, int *w, const uint8_t **next);
int sub_text(uint32_t *px, int pw, int ph, int x, int y, const uint8_t *s, const uint8_t *e);
static uint32_t g_px[SW * SH]; static uint8_t g_cur[512]; static int g_on;
static int is_jp(const uint8_t *s) { for (; s && *s; s++) if (JP2(s)) return 1; return 0; }
static void render(const uint8_t *s)
{
    uint8_t b[512]; const uint8_t *e[2], *n[2]; int w[2], k = 0, i, lh = 23, j = 0;
    if (g_on && !strncmp((char *)g_cur, (char *)s, 511)) return;
    strncpy((char *)g_cur, (char *)s, 511); g_on = 1; memset(g_px, 0, sizeof g_px);
    for (i = 0; s[i] && j < 508; ) {      /* 半角は全角に、元の字形だけの字（™ など）は省く */
        if (JP2(s + i)) { if (!RAWCODE(s[i])) { b[j++] = s[i]; b[j++] = s[i + 1]; } i += 2; continue; }
        if (s[i] == ' ') { b[j++] = 0xa1; b[j++] = 0xa1; } else if (s[i] == '%') { b[j++] = 0xa1; b[j++] = 0xf3; } else if (isalnum(s[i])) { b[j++] = 0xa3; b[j++] = s[i] | 0x80; }
        i++;
    }
    b[j] = 0; n[0] = b;
    for (k = 0; k < 2; k++) { sub_line(k ? n[1] : b, SW - 16, &e[k], &w[k], k ? &n[0] : &n[1]); if (k == 0 && !*n[1]) { k = 1; break; } }
    for (i = 0; i < k; i++) sub_text(g_px, SW, SH, (SW - w[i]) / 2, SH - 3 - (k - i) * lh, i ? n[1] : b, e[i]);
#ifdef EMJP_TEST
    test_rec("B", (char *)s); if (k == 2 && *n[0]) test_rec("OVER", (char *)s);
#endif
}
/* 1 点ぶんを、写し先の色の並びで重ねる */
static void blend(uint8_t *d, int fmt, uint32_t c)
{
    int a = c >> 24, r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, R, G, B, v;
    if (!a) return;
#define MX(o, n) ((o) + ((n) - (o)) * a / 255)
    switch (fmt) {
    case 1: case 3: case 5: d[0] = (uint8_t)MX(d[0], b); d[1] = (uint8_t)MX(d[1], g); d[2] = (uint8_t)MX(d[2], r); break;
    case 2: case 4: case 6: d[0] = (uint8_t)MX(d[0], r); d[1] = (uint8_t)MX(d[1], g); d[2] = (uint8_t)MX(d[2], b); break;
    case 8: case 9: v = *(uint16_t *)d; R = v >> 7 & 0xf8; G = v >> 2 & 0xf8; B = v << 3 & 0xf8; R = MX(R, r); G = MX(G, g); B = MX(B, b); *(uint16_t *)d = (uint16_t)((v & 0x8000) | (R >> 3) << 10 | (G >> 3) << 5 | B >> 3); break;
    case 10: v = *(uint16_t *)d; R = v >> 8 & 0xf8; G = v >> 3 & 0xfc; B = v << 3 & 0xf8; R = MX(R, r); G = MX(G, g); B = MX(B, b); *(uint16_t *)d = (uint16_t)((R >> 3) << 11 | (G >> 2) << 5 | B >> 3); break;
    }
}
typedef int(__stdcall *CP_t)(void *, void *, int, uint32_t, uint32_t, uint32_t, uint32_t); static CP_t o_copy;
/* 動画は前のコマから変わった所だけを書くので、字幕の下の絵を取っておき、次のコマの前に戻す */
static struct { uint8_t *dst; int pitch, bpp, rows; uint8_t px[SW * SH * 4]; } g_sv[4]; static int g_nsv;
static int g_band;
static int __stdcall c_copy(char *mv, uint32_t *bink, uint8_t *dst, int pitch, uint32_t dh, uint32_t x, uint32_t y, uint32_t flags)
{
    int r, k, f = flags & 15, bpp = f == 1 || f == 2 ? 3 : f >= 3 && f <= 6 ? 4 : 2, i, j; char *t = *(char **)(mv + 0x182c); const uint8_t *s;
    for (k = 0; k < 4; k++) if (g_sv[k].dst == dst && dst) { if (g_sv[k].pitch == pitch && g_sv[k].bpp == bpp && SY + g_sv[k].rows <= (int)dh) for (j = 0; j < g_sv[k].rows; j++) memcpy(dst + (SY + j) * pitch, g_sv[k].px + j * SW * bpp, SW * bpp); g_sv[k].dst = 0; }
    r = o_copy(bink, dst, pitch, dh, x, y, flags);
    s = t ? *(const uint8_t **)(t + 4) : 0;
    if (is_jp(s) && dst && f && f <= 10 && f != 7 && pitch >= SW * bpp) {
        render(s); k = g_nsv++ & 3; g_sv[k].dst = dst; g_sv[k].pitch = pitch; g_sv[k].bpp = bpp; g_sv[k].rows = min(SH, (int)dh - SY); if (g_sv[k].rows < 0) g_sv[k].rows = 0;
        for (j = 0; j < g_sv[k].rows; j++) memcpy(g_sv[k].px + j * SW * bpp, dst + (SY + j) * pitch, SW * bpp);
        for (j = 0; j < SH && SY + j < (int)dh; j++) for (i = 0; i < SW; i++) blend(dst + (SY + j) * pitch + i * bpp, f, g_px[j * SW + i]);
    } else g_on = 0;
#ifdef EMJP_TEST
    { static int once; if (!once++) glog("movie %d x %d dst %p pitch %d h %d at %d,%d flags %x", bink[0], bink[1], dst, pitch, dh, x, y, flags); }
    test_movie(dst, pitch, (int)dh, f, bpp, g_on ? g_px + (450 - SY) * SW : 0, g_band);
#endif
    return r;
}
static __declspec(naked) void h_copy(void) { __asm { pop eax } __asm { push esi } __asm { push eax } __asm { jmp c_copy } }   /* 呼び出し元の esi が動画の管理データ */
typedef int(__stdcall *DT_t)(HDC, LPCSTR, int, LPRECT, UINT); static DT_t o_dt;
static int __stdcall h_dt(HDC dc, LPCSTR s, int n, LPRECT rc, UINT f)
{
    static uint32_t b[SW * 30]; BITMAPINFO bi = { 0 }; int i;
    if (!is_jp((const uint8_t *)s) || rc->top != 450) return o_dt(dc, s, n, rc, f);
    render((const uint8_t *)s); g_band = 1; memset(b, 0, sizeof b);
    for (i = 0; i < SW * 30; i++) blend((uint8_t *)(b + i), 3, g_px[(450 - SY) * SW + i]);
    bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = SW; bi.bmiHeader.biHeight = -30; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    i = SetDIBitsToDevice(dc, 0, 450, SW, 30, 0, 0, 0, 30, b, &bi, DIB_RGB_COLORS);
    return i;
}
int movie_init(void)
{
    HMODULE e = GetModuleHandleA(0); int a = iat_hook(e, "binkw32.dll", "_BinkCopyToBuffer@28", h_copy, (void **)&o_copy), b = iat_hook(e, "USER32.dll", "DrawTextA", h_dt, (void **)&o_dt);
    glog("movie %d %d", a, b); return a && b;
}
