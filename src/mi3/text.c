/* 文章の差し替え
 *  ゲームの文は「/札/英文」の形で来る。札で MI3_JP\text.txt（UTF-8、札<TAB>訳）を引いて訳に替える。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmjp.h"

typedef struct { char tag[13]; char *ja; } Ent;
static Ent *g_e; static int g_ne; static char *g_pool;

/* 元の字形にしかない字（0x80 以上の 1 バイト）を 2 バイトの入れ物に直す */
int code_norm(const uint8_t *s, uint8_t *d, int cap)
{
    uint8_t *o = d, *e = d + cap - 5;
    while (*s && o < e) {
        if (*s == 0xff) { int k = !s[1] ? 1 : (s[1] == 1 || s[1] == 2 || s[1] == 3 || s[1] == 8) ? 2 : 0; if (!k) { *o++ = *s++; *o++ = *s++; { int i; for (i = 0; i < 4 && o < e + 4; i++) *o++ = *s++; } continue; } while (k--) *o++ = *s++; }
        else if (JP2(s)) { *o++ = *s++; *o++ = *s++; }
        else if (*s >= 0x80) { int b = *s++ - 0x80; *o++ = (uint8_t)(0xa9 + b / 94); *o++ = (uint8_t)(0xa1 + b % 94); }
        else *o++ = *s++;
    }
    *o = 0; return (int)(o - d);
}
static int cmp(const void *a, const void *b) { return strcmp(((const Ent *)a)->tag, ((const Ent *)b)->tag); }
static const char *find(const char *tag) { Ent k, *r; strncpy(k.tag, tag, 12); k.tag[12] = 0; r = (Ent *)bsearch(&k, g_e, g_ne, sizeof(Ent), cmp); return r ? r->ja : 0; }

/* UTF-8 の訳を中の文字コードに直す。入りきらない分は捨てて 0 を返す */
int to_euc(const char *t, char *o, int cap, const char *who)
{
    char *e = o + cap - 3; static int bad; (void)who;
    while (*t && o < e) {
        wchar_t w[3]; char b[8]; BOOL ud = 0; int k, m; uint8_t c = (uint8_t)*t;
        if (c == '\\' && t[1] == 'n') { *o++ = '\n'; t += 2; continue; }
        if (c == '\\' && t[1] == 'v') { *o++ = 0x0b; t += 2; continue; }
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
    g_e = (Ent *)calloc(nl + 2, sizeof(Ent)); o = g_pool = (char *)malloc(n + 300); if (!g_e || !g_pool) return 0;
    p = f; if (!memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (; *p; p = q) {
        char *t, *e; Ent *x = &g_e[g_ne]; int i;
        q = strchr(p, '\n'); if (q) *q++ = 0; else q = p + strlen(p);
        e = p + strlen(p); if (e > p && e[-1] == '\r') *--e = 0;
        if (*p == '#' || !(t = strchr(p, '\t')) || t - p > 12 || t == p || !t[1]) continue;
        *t++ = 0; for (i = 0; p[i]; i++) x->tag[i] = (char)toupper((uint8_t)p[i]);
        x->ja = o;
        if (!to_euc(t, o, 252, x->tag)) glog("too long %s", x->tag);
        o += strlen(o) + 1; g_ne++;
    }
    free(f); qsort(g_e, g_ne, sizeof(Ent), cmp); glog("text %d entries", g_ne);
    return g_ne;
}

typedef void(__fastcall *XLAT_t)(void *, int, const uint8_t *, uint8_t *); static XLAT_t o_xlat;
static void __fastcall h_xlat(void *vm, int d, const uint8_t *s, uint8_t *out)
{
    char tag[13]; const char *ja = 0; int i; uint8_t t[2048];
    o_xlat(vm, d, s, out);
    if (((uint8_t *)vm)[0x79] != 8) return;
    if (s[0] == '/') {
        for (i = 0; i < 12 && s[i + 1] && s[i + 1] != '/'; i++) tag[i] = (char)toupper(s[i + 1]); tag[i] = 0;
        if (s[i + 1] == '/' && s[i + 2] && strcmp(tag, "PU_M001") && strcmp(tag, "PU_M002") && strncmp(tag, "BT_", 3)) ja = find(tag);   /* BT_ は ScummVM 自身の窓の文 */
    }
#ifdef CMJP_TEST
    { char u[600]; _snprintf(u, 599, "%.12s\t%s", s[0] == '/' ? (char *)s : "-", ja ? ja : (char *)out); u[599] = 0; test_rec(ja ? "T" : "E", u); }
#endif
    if (ja) { strcpy((char *)out, ja); return; }
    i = code_norm(out, t, 384); memcpy(out, t, i + 1);
}

/* 動詞の行「動詞 物1 前置詞 物2」を日本語の順に直す。動詞・前置詞の訳は「～を使う」「～に」の形 */
#define TILDE "\xa1\xc1"
static int sentence(uint8_t *s, int n, int cap)
{
    char b[400], r[400], *f[4] = { "", "", "", "" }, *p, *v; int k = 0;
    if (n >= 390 || memcmp(s, TILDE, 2)) return n;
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
    r[399] = 0; if ((int)strlen(r) >= cap) return n;
    strcpy((char *)s, r); return (int)strlen(r);
}
int verb_split(uint8_t *s, int n, int cap);
typedef int(__fastcall *CONV_t)(void *, int, const uint8_t *, uint8_t *, int); static CONV_t o_conv;
static int __fastcall h_conv(void *vm, int d, const uint8_t *s, uint8_t *out, int cap)
{
    int n = o_conv(vm, d, s, out, cap);
    if (((uint8_t *)vm)[0x79] != 8 || !s || s == out) return n;
    if ((s[0] == 0xff || !_strnicmp((const char *)s, "/PU_M001/", 9) || !_strnicmp((const char *)s, "/PU_M002/", 9)) && !memcmp(out, TILDE, 2)) n = sentence(out, (int)strlen((char *)out), cap);      /* 動詞の行は変数だけか、ひな形 PU_M001・002 でできている */
    if (cap == 0x180) n = verb_split(out, (int)strlen((char *)out), cap);
#ifdef CMJP_TEST
    test_rec("C", (char *)out);
#endif
    return n;
}
int text_init(void)
{
    return load() && hook(S_XLAT, h_xlat, (void **)&o_xlat) && hook(S_CONV, h_conv, (void **)&o_conv);
}
