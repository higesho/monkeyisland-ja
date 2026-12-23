/* 文章の差し替え
 *  ゲームの文は「/札/英文」の形で来る。札で MI4_JP\text.txt（UTF-8、札<TAB>訳）を引いて訳に替える。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "emjp.h"

typedef struct { char tag[16]; char *ja; } Ent;
static Ent *g_e; static int g_ne; static char *g_pool;

static int cmp(const void *a, const void *b) { return strcmp(((const Ent *)a)->tag, ((const Ent *)b)->tag); }
static const char *find(const char *tag) { Ent k, *r; strncpy(k.tag, tag, 15); k.tag[15] = 0; r = (Ent *)bsearch(&k, g_e, g_ne, sizeof(Ent), cmp); return r ? r->ja : 0; }

/* UTF-8 の訳を中の文字コードに直す。入りきらない分は捨てて 0 を返す */
static int to_euc(const char *t, char *o, int cap, const char *who)
{
    char *e = o + cap - 3; static int bad; (void)who;
    while (*t && o < e) {
        wchar_t w[3]; char b[8]; BOOL ud = 0; int k, m; uint8_t c = (uint8_t)*t;
        if (c == '\\' && t[1] == 'n') { *o++ = '\n'; t += 2; continue; }
        if (c < 0x80) { *o++ = c; t++; continue; }
        k = c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : 2; m = MultiByteToWideChar(CP_UTF8, 0, t, k, w, 3); t += k;
        if (w[0] == 0x2014) w[0] = 0x2015; else if (w[0] == 0xff5e) w[0] = 0x301c; else if (w[0] == 0xff0d) w[0] = 0x2212;
        if (m == 1 && WideCharToMultiByte(20932, 0, w, 1, b, 8, 0, &ud) == 2 && !ud && JP2(b) && !RAWCODE(b[0])) { *o++ = b[0]; *o++ = b[1]; continue; }
        ud = 0;
        if (m == 1 && WideCharToMultiByte(1252, WC_NO_BEST_FIT_CHARS, w, 1, b, 8, 0, &ud) == 1 && !ud && (uint8_t)b[0] >= 0x80) { int v = (uint8_t)b[0] - 0x80; *o++ = (char)(0xa9 + v / 94); *o++ = (char)(0xa1 + v % 94); continue; }
        if (bad++ < 40) glog("char error %s U+%04x", who, w[0]);
        *o++ = '?';
    }
    *o = 0; return !*t;
}
static int load(void)
{
    DWORD n; char *f = (char *)read_file("text.txt", &n), *p, *q, *o; int nl = 0;
    if (!f) return 0;
    for (p = f; *p; p++) if (*p == '\n') nl++;
    g_e = (Ent *)calloc(nl + 2, sizeof(Ent)); o = g_pool = (char *)malloc(n + 2100); if (!g_e || !g_pool) return 0;
    p = f; if (!memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (; *p; p = q) {
        char *t, *e; Ent *x = &g_e[g_ne]; int i;
        q = strchr(p, '\n'); if (q) *q++ = 0; else q = p + strlen(p);
        e = p + strlen(p); if (e > p && e[-1] == '\r') *--e = 0;
        if (*p == '#' || !(t = strchr(p, '\t')) || t - p > 15 || t == p || !t[1]) continue;
        *t++ = 0; for (i = 0; p[i]; i++) x->tag[i] = (char)tolower((uint8_t)p[i]);
        x->ja = o;
        if (!to_euc(t, o, 2000, x->tag)) glog("too long %s", x->tag);
        o += strlen(o) + 1; g_ne++;
    }
    free(f); qsort(g_e, g_ne, sizeof(Ent), cmp); glog("text %d entries", g_ne);
    return g_ne;
}

/* ゲームの文の引き手。元の表より先に訳を引く */
typedef const char *(__cdecl *LOOK_t)(const char *); static LOOK_t o_look;
static const char *__cdecl h_look(const char *s)
{
    char tag[16]; const char *ja = 0, *r; int i;
    if (s && s[0] == '/') {
        for (i = 0; i < 15 && s[i + 1] && s[i + 1] != '/'; i++) tag[i] = (char)tolower((uint8_t)s[i + 1]); tag[i] = 0;
        if (s[i + 1] == '/') ja = find(tag);
    }
    r = ja ? ja : o_look(s);
#ifdef EMJP_TEST
    if (s && s[0] == '/') { char u[900]; _snprintf(u, 899, "%s\t%s", tag, r); u[899] = 0; test_rec(ja ? "T" : "E", u); }
#endif
    return r;
}

/* 動詞の行「動詞 物1 前置詞 物2」を日本語の順に直す。動詞・前置詞の訳は「～を使う」「～に」の形 */
#define TILDE "\xa1\xc1"
int sentence(uint8_t *s)
{
    int n = (int)strlen((char *)s);
    char b[400], r[400], *f[4] = { "", "", "", "" }, *p, *v; int k = 0;
    if (n >= 390 || memcmp(s, TILDE, 2)) return 0;
    strcpy(b, (char *)s); f[0] = p = b;
    while (k < 3 && (p = strchr(p, ' '))) { *p++ = 0; f[++k] = p; }
    for (k = 0; k < 4; k++) { for (p = f[k] + strlen(f[k]); p > f[k] && p[-1] == ' '; ) *--p = 0; }
    v = f[0] + 2;
#define O1 (*f[1] ? f[1] : "\xb2\xbf")
    if (!*f[2]) _snprintf(r, 399, "%s%s%s", O1, v, f[3]);
    else {
        const char *pr = memcmp(f[2], TILDE, 2) ? f[2] : f[2] + 2, *o2 = *f[3] ? f[3] : "\xa1\xc4\xa1\xc4";
        if (!memcmp(v, "\xa4\xf2", 2) || !memcmp(v, "\xa4\xcb", 2) || !memcmp(v, "\xa4\xc7", 2)) _snprintf(r, 399, "%s%.2s%s%s%s", O1, v, o2, pr, v + 2);
        else _snprintf(r, 399, "%s%s%s%s", o2, pr, O1, v);
    }
    r[399] = 0; if ((int)strlen(r) > n) return 0;
    strcpy((char *)s, r); return 1;
}
int text_init(void) { return load() && hook(S_LOOKUP, h_look, (void **)&o_look); }
