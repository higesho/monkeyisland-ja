/* ScummVM のメニュー（F1/F5 の窓など）の文字
 *  窓の文を 1 行ずつ描く関数に差し込み、MI3_JP\menu.txt（UTF-8、英文<TAB>訳）にある文だけ日本語で描く。ない文は元のまま
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmjp.h"
typedef struct { char *en, *ja; } Ent;
static Ent *g_m; static int g_n;
static int cmp(const void *a, const void *b) { return strcmp(((const Ent *)a)->en, ((const Ent *)b)->en); }
typedef struct { uint32_t len; const char *s; } Str;
typedef struct { uint16_t w, h, pitch, pad; uint8_t *px; uint8_t bpp; } Surf;
typedef void(__fastcall *GUI_t)(void *, int, Surf *, const Str *, int, int, int, uint32_t, int, int, int); static GUI_t o_gui;
typedef int(__fastcall *FH_t)(void *, int);
static void __fastcall h_gui(void *f, int d, Surf *sf, const Str *s, int x, int y, int w, uint32_t color, int align, int dx, int ell)
{
    Ent k, *r = 0;
    if (s->s && s->len > 1) { k.en = (char *)s->s; r = (Ent *)bsearch(&k, g_m, g_n, sizeof(Ent), cmp); }
#ifdef CMJP_TEST
    if (s->s && s->len) { char u[600]; _snprintf(u, 599, "%d %d %d %d\t%s", x, y, w, align, s->s); u[599] = 0; test_rec(r ? "G" : "g", u); }
#endif
    if (!r || (sf->bpp != 2 && sf->bpp != 4)) { o_gui(f, d, sf, s, x, y, w, color, align, dx, ell); return; }
    menu_text(sf->px, sf->pitch, sf->w, sf->h, sf->bpp, x, y, w, ((FH_t)(*(void ***)f)[2])(f, 0), (const uint8_t *)r->ja, color, align);
}
/* 読めないときや差し込めないときは、メニューが英語のままになるだけ */
void gui_init(void)
{
    DWORD n; char *f = (char *)read_file("menu.txt", &n), *p, *q; int nl = 0;
    if (!f) return;
    for (p = f; *p; p++) if (*p == '\n') nl++;
    g_m = (Ent *)calloc(nl + 2, sizeof(Ent)); if (!g_m) return;
    p = f; if (!memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (; *p; p = q) {
        char *t, *e, b[512];
        q = strchr(p, '\n'); if (q) *q++ = 0; else q = p + strlen(p);
        e = p + strlen(p); if (e > p && e[-1] == '\r') *--e = 0;
        if (*p == '#' || !(t = strchr(p, '\t')) || t == p || !t[1]) continue;
        *t++ = 0; to_euc(t, b, sizeof b, p); g_m[g_n].en = p; g_m[g_n++].ja = _strdup(b);
    }
    qsort(g_m, g_n, sizeof(Ent), cmp); glog("menu %d", g_n);
    if (g_n) hook(S_GUI, h_gui, (void **)&o_gui);
}
