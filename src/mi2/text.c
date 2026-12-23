/* 文章の差し替え
 *  言語は英語のまま動かし、読み込んだ直後の台詞表と画面の文の英語の欄を訳に替える。
 *  MI2_JP\text.txt（UTF-8）: 種類と番号:英文のハッシュ<TAB>訳   s=台詞 u=画面の文 h=ヒントほか（英文だけで引く） c=会話の選択肢（同じ英文で主人公の訳が違うとき） w=文の中に埋め込まれる語 t=変数の入る文（tの後は変数の前後の英文の長さ）
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mijp.h"

typedef struct { uint32_t h; int no; char kind; char *ja; short f[4]; int nf; } Ent;
static Ent *g_e; static int g_ne;
static int *g_ix; static uint32_t g_ixm;            /* ハッシュ→項目（種類ごとに最初の 1 つ） */
static int *g_no[2]; static int g_nn[2];             /* 台詞・画面の文: 番号→項目 */
static char *g_pool; static uint32_t g_pl;           /* 訳の置き場。各訳の直前 4 バイトに元の英文の位置を入れる */

static uint32_t fnv(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }

static int ecmp(char kind, const char *en)
{
    uint32_t h = fnv(en), i;
    for (i = h & g_ixm; g_ix[i] >= 0; i = (i + 1) & g_ixm) if (g_e[g_ix[i]].h == h && g_e[g_ix[i]].kind == kind) return g_ix[i];
    return -1;
}
static int load(void)
{
    DWORD n; char *f = (char *)read_file("text.txt", &n), *p, *q; int k, nl = 0, bad = 0; wchar_t w[2048]; uint32_t i;
    if (!f) return 0;
    for (p = f; *p; p++) if (*p == '\n') nl++;
    g_e = (Ent *)calloc(nl + 2, sizeof(Ent)); g_pool = (char *)malloc(n + nl * 8 + 64);
    if (!g_e || !g_pool) return 0;
    p = f; if (!memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    for (; *p; p = q) {
        char *t, *c, *e; int m, z; Ent *x = &g_e[g_ne]; BOOL ud = FALSE;
        q = strchr(p, '\n'); if (q) *q++ = 0; else q = p + strlen(p);
        e = p + strlen(p); if (e > p && e[-1] == '\r') *--e = 0;
        if ((*p != 's' && *p != 'u' && *p != 'h' && *p != 'c' && *p != 'w' && *p != 't') || !(c = strchr(p, ':')) || !(t = strchr(c, '\t'))) continue;
        x->kind = *p; x->no = atoi(p + 1); x->h = strtoul(c + 1, 0, 16); t++;
        if (*p == 't') { const char *d = p + 1; for (x->nf = 0; x->nf < 4; ) { x->f[x->nf++] = (short)atoi(d); while (*d >= '0' && *d <= '9') d++; if (*d++ != '.') break; } }
        for (c = t; *c; c++) if (c[0] == '\\' && c[1] == 'n') { *c = '\n'; memmove(c + 1, c + 2, strlen(c + 2) + 1); }
        m = MultiByteToWideChar(CP_UTF8, 0, t, -1, w, 2048); if (m <= 0) continue;
        g_pl = (g_pl + 7) & ~3u; x->ja = g_pool + g_pl; *(const char **)(x->ja - 4) = 0;
        z = WideCharToMultiByte(20932, 0, w, -1, x->ja, 4096, "?", &ud);
        if (z <= 0) { glog("conv error %d line %s", GetLastError(), p); continue; }
        if (ud && bad++ < 20) glog("char error %s", p);
        g_pl += z; g_ne++;
    }
    free(f);
    for (g_ixm = 1; g_ixm < (uint32_t)g_ne * 2 + 16; g_ixm <<= 1); g_ix = (int *)malloc(g_ixm * 4); memset(g_ix, 0xff, g_ixm * 4); g_ixm--;
    for (k = 0; k < g_ne; k++) {
        Ent *x = &g_e[k]; int d = 0;
        for (i = x->h & g_ixm; g_ix[i] >= 0; i = (i + 1) & g_ixm) if (g_e[g_ix[i]].h == x->h && g_e[g_ix[i]].kind == x->kind) { d = 1; break; }
        if (!d) g_ix[i] = k;
        if ((x->kind == 's' || x->kind == 'u') && x->no >= g_nn[x->kind == 'u']) g_nn[x->kind == 'u'] = x->no + 1;
    }
    for (k = 0; k < 2; k++) { g_no[k] = (int *)malloc(g_nn[k] * 4 + 4); memset(g_no[k], 0xff, g_nn[k] * 4 + 4); }
    for (k = 0; k < g_ne; k++) if (g_e[k].kind == 's' || g_e[k].kind == 'u') g_no[g_e[k].kind == 'u'][g_e[k].no] = k;
    glog("text %d entries, pool %u, bad %d", g_ne, g_pl, bad);
    return g_ne;
}
static char *find(int u, int no, const char *en)
{
    int k = no < g_nn[u] ? g_no[u][no] : -1; char *j;
    if (k < 0 || g_e[k].h != fnv(en)) k = ecmp(u ? 'u' : 's', en);      /* 並びが変わっていたら英文で引く */
    if (k < 0) return 0;
    j = g_e[k].ja; if (!*(const char **)(j - 4)) *(const char **)(j - 4) = en;
    return j;
}
/* ---- 「動詞 物 前置詞 物」の文を日本語の語順にする ---- */
#define J_WO  "\xa4\xf2"        /* を */
#define J_NI  "\xa4\xcb"        /* に */
#define J_TO  "\xa4\xc8"        /* と */
#define J_HE  "\xa4\xd8"        /* へ */
#define J_DOT "\xa1\xc4"        /* … */
#define J_MAI "\xcb\xe7"        /* 枚 */
static const struct { const char *en, *pt; } g_verb[] = {
    {"Look and reach", J_WO}, {"Open", J_WO}, {"Close", J_WO}, {"Give", J_WO}, {"Turn On", J_WO}, {"Turn Off", J_WO}, {"Push", J_WO}, {"Pull", J_WO}, {"Use", J_WO},
    {"Look at", J_WO}, {"Walk to", J_HE}, {"Pick up", J_WO}, {"Talk to", J_TO}, {"Hit", J_WO}, {"Shove", J_WO}, {"Taunt", J_WO}, {"Tickle", J_WO}, {"Prod", J_WO},
    {"Finger", J_NI}, {"Fondle", J_WO}, {"Tap", J_WO}, {"Stroke", J_WO}, {"Handle", J_WO}, {"Feel", J_NI}, {"Annoy", J_WO}, {"Bother", J_WO}, {"Poke", J_WO}, {"Receive", J_WO},
    {"Get", J_WO}, {"Throw", J_WO}, {"throw", J_WO}, {"hypnotize", J_NI}, {"Tease", J_WO}, {"Jab", J_WO} };
#define NVERB (sizeof g_verb / sizeof *g_verb)
static const char *g_vja[NVERB];

static const char *ui(const char *en) { int k = ecmp('u', en); return k < 0 ? 0 : g_e[k].ja; }
/* 両端の空白を除いて写す */
static void trim(char *o, const char *a, const char *b, int cap) { int n; while (a < b && *a == ' ') a++; while (b > a && b[-1] == ' ') b--; n = (int)(b - a); if (n > cap - 1) n = cap - 1; memcpy(o, a, n); o[n] = 0; }
/* 物の名前。知らない英語なら 0 */
static int tmpl(const char *s, char *o);
static int noun(char *o, const char *n)
{
    const char *j; int c;
    if (has_jp(n, 0xffffff)) { strcpy(o, n); return 1; }
    if ((j = ui(n))) { strcpy(o, j); return 1; }
    while (*n == ' ') n++;
    for (c = 0; n[c] >= '0' && n[c] <= '9'; c++);
    if (c && n[c] == ' ' && (j = ui(!strcmp(n + c + 1, "pieces o' eight") ? "piece o' eight" : n + c + 1))) { sprintf(o, "%s%.*s" J_MAI, j, c, n); return 1; }     /* 「12 pieces of eight」 */
    return (c || !strncmp(n, "piece", 5)) && tmpl(n, o);
}
static int sentence(const char *s, char *o)
{
    static const char *pre[] = {" with ", " to ", " on ", " in ", " with", " to", " on", " in", " " J_TO " ", " " J_NI " ", " " J_TO, " " J_NI};
    int v, k; const char *r = 0, *p; char a[256], b[256], ja[512], jb[512]; size_t L = strlen(s);
    if (L > 240) return 0;
    for (v = 0; v < NVERB; v++) {
        const char *c[2]; int i, l; c[0] = g_vja[v]; c[1] = g_verb[v].en;
        for (i = 0; i < 2 && !r; i++) if (c[i] && (l = (int)strlen(c[i]), !strncmp(s, c[i], l) && s[l] == ' ')) r = s + l;
        if (r) break;
    }
    if (!r || !g_vja[v]) return 0;
    trim(a, r, s + L, 256); if (!*a) { strcpy(o, g_vja[v]); return 1; }
    if (noun(ja, a) && !strchr(a, ' ')) { sprintf(o, "%s%s%s", ja, g_verb[v].pt, g_vja[v]); return 1; }
    if (ui(a)) { sprintf(o, "%s%s%s", ui(a), g_verb[v].pt, g_vja[v]); return 1; }
    for (k = 0; k < sizeof pre / sizeof *pre; k++)
        for (p = r; (p = strstr(p, pre[k])); p++) {
            const char *e = p + strlen(pre[k]);
            if (e[-1] != ' ' && *e) continue;
            trim(a, r, p, 256); trim(b, e, s + L, 256);
            if (!*a || !noun(ja, a) || (*b && !noun(jb, b))) continue;
            sprintf(o, "%s" J_WO "%s" J_NI "%s", ja, *b ? jb : J_DOT, g_vja[v]); return 1;
        }
    trim(a, r, s + L, 256); if (!noun(ja, a)) { strcpy(ja, a); glog("noun? %s", a); }
    sprintf(o, "%s%s%s", ja, g_verb[v].pt, g_vja[v]); return 1;
}
/* 会話の選択肢: 台詞の表を英文で引く。原作の「^」は「...」 */
static const char *choice(const char *s)
{
    char t[1024]; int k, n = 0; const char *p;
    if (strchr(s, '^')) { for (p = s; *p && n < 1000; p++) { if (*p == '^') { memcpy(t + n, "...", 3); n += 3; } else t[n++] = *p; } t[n] = 0; s = t; }
    if ((k = ecmp('c', s)) < 0) k = ecmp('s', s);
    return k < 0 ? 0 : g_e[k].ja;
}
/* 枚数の入る選択肢と、セーブの日付（月-日-年 → 年/月/日） */
static int numbered(const char *s, char *o)
{
    static const char *t[][2] = {{"30", " pieces of eight?"}, {"174", " pieces of eight."}}; char e[256]; const char *a, *b, *j, *q; int i, m, d, y, h, n, c = 0;
    if (strlen(s) == 16 && sscanf(s, "%2d-%2d-%4d %2d:%2d%n", &m, &d, &y, &h, &n, &c) == 5 && c == 16) { sprintf(o, "%04d/%02d/%02d %02d:%02d", y, m, d, h, n); return 1; }
    if (strlen(s) > 100) return 0;
    for (a = s; *a && (*a < '0' || *a > '9'); a++); for (b = a; *b >= '0' && *b <= '9'; b++);
    for (i = 0; b > a && i < 2; i++) if (!strcmp(b, t[i][1])) {
        sprintf(e, "%.*s%s%s", (int)(a - s), s, t[i][0], b);
        if (!(j = choice(e)) || !(q = strstr(j, t[i][0]))) continue;
        sprintf(o, "%.*s%.*s%s", (int)(q - j), j, (int)(b - a), a, q + strlen(t[i][0])); return 1;
    }
    return 0;
}
/* 埋め込まれた語 */
static const char *word(const char *t)
{
    int k; if (!t[0]) return 0;
    if ((k = ecmp('w', t)) < 0 && t[1] && t[2] && (k = ecmp('u', t)) < 0) return choice(t);
    return k < 0 ? 0 : g_e[k].ja;
}
/* 訳文の中に英語のまま入った語（色、骨、景品、物の名前など）を訳す */
static int embed(const char *s, char *o)
{
    int hit = 0; char *q = o, t[512]; size_t L = strlen(s);
    if (L > 700 || !has_jp(s, 0xffffff)) return 0;
    while (*s) {
        if ((uint8_t)*s >= 0xa1 && (uint8_t)s[1] >= 0xa1) { *q++ = *s++; *q++ = *s++; continue; }
        if ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z')) {
            const char *e = s, *j = 0; int n;
            while (*e && *e != '\n' && (uint8_t)*e < 0x80) e++;
            for (n = (int)(e - s); n > 0 && n < 500; ) {
                memcpy(t, s, n); t[n] = 0; if ((j = word(t))) break;
                n--; while (n > 0 && ((s[n - 1] >= 'A' && s[n - 1] <= 'Z') || (s[n - 1] >= 'a' && s[n - 1] <= 'z')) && s[n] != ' ' && ((s[n] >= 'a' && s[n] <= 'z') || (s[n] >= 'A' && s[n] <= 'Z'))) n--;
            }
            if (j && (q - o) + strlen(j) < 900) { strcpy(q, j); q += strlen(j); s += n; hit = 1; continue; }
            while (s < e && ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z'))) *q++ = *s++;
            continue;
        }
        *q++ = *s++;
    }
    *q = 0; return hit;
}
/* 変数の入る文が英語のまま来たとき: 変数の前後の固定した部分だけを照合し、訳の {1} {2} に入れる */
static uint32_t fnvn(uint32_t h, const char *s, int n) { while (n-- > 0) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static int fill(const Ent *x, const char *s, const int *a, const int *b, char *o)
{
    const char *j; char *q = o; if (has_jp(s, 0xffffff)) return 0;
    for (j = x->ja; *j; ) {
        if (*j == '{' && j[1] >= '1' && j[1] <= '3' && j[2] == '}') {
            char t[256]; const char *w; int i = j[1] - '1', n = b[i] - a[i]; if (n > 250) return 0;
            memcpy(t, s + a[i], n); t[n] = 0; w = word(t); if (!w) w = t; if (q - o + strlen(w) > 900) return 0;
            strcpy(q, w); q += strlen(w); j += 3;
        } else *q++ = *j++;
    }
    *q = 0; return 1;
}
static int tmpl(const char *s, char *o)
{
    int k, L = (int)strlen(s), i; int a[3], b[3];
    while (*s == ' ' && s[strspn(s, " ")] >= '0' && s[strspn(s, " ")] <= '9') { s++; L--; }
    if (L > 300) return 0;
    for (k = 0; k < g_ne; k++) {
        const Ent *x = &g_e[k]; uint32_t h; int e;
        if (x->kind != 't') continue;
        for (i = e = 0; i < x->nf; i++) e += x->f[i];
        if (L <= e) continue;
        if (!x->f[0]) { for (i = 0; s[i] >= '0' && s[i] <= '9'; i++); if (!i || (x->f[1] && s[i] != ' ')) continue; }     /* 変数で始まる文は数だけ */
        h = fnvn(2166136261u, s, x->f[0]); e = L - x->f[x->nf - 1]; a[0] = x->f[0];
        if (x->nf == 2) { if (fnvn(h, s + e, x->f[1]) == x->h) { b[0] = e; return fill(x, s, a, b, o); } }
        else for (i = a[0] + 1; i + x->f[1] < e; i++)
            if (fnvn(fnvn(h, s + i, x->f[1]), s + e, x->f[2]) == x->h) { b[0] = i; a[1] = i + x->f[1]; b[1] = e; return fill(x, s, a, b, o); }
    }
    return 0;
}
/* 組み立てた文の置き場（元の文ごとに 1 つ） */
typedef struct { char *en, *ja; } Made; static Made g_made[4096];
static CRITICAL_SECTION g_mcs;
static const char *made(const char *s)
{
    char o[1200]; uint32_t h = fnv(s) & 4095, i; const char *r = s;
    EnterCriticalSection(&g_mcs);
    for (i = 0; i < 64; i++, h = (h + 1) & 4095) {
        if (!g_made[h].en) { if (numbered(s, o) || tmpl(s, o) || (*s && strchr(" 0123456789", *s) && noun(o, s) && !has_jp(s, 0xffffff)) || sentence(s, o) || embed(s, o)) { g_made[h].en = _strdup(s); r = g_made[h].ja = _strdup(o); } break; }
        if (!strcmp(g_made[h].en, s)) { r = g_made[h].ja; break; }
    }
    LeaveCriticalSection(&g_mcs);
#ifdef MIJP_TEST
    if (r != s) { extern const char *g_last; g_last = r; }
#endif
    return r;
}
/* 表を通らない英文（ヒント、プログラムの中の文、組み立てた文）。訳がなければそのまま */
const char *late(const char *s)
{
    int k; size_t L; if (!s || !*s || (s >= g_pool && s < g_pool + g_pl)) return s;
    if ((k = ecmp('h', s)) >= 0) return g_e[k].ja;
    L = strlen(s);
    if (*s == ' ' || s[L - 1] == ' ') {             /* 前後に空白のついた文 */
        char t[2048]; if (L < 2048) { trim(t, s, s + L, 2048); if (*t && (k = ecmp('h', t)) >= 0) return g_e[k].ja; if (*t) { const char *c = choice(t); if (c) return c; } }
    } else if (L > 1) { const char *c = choice(s); if (c) return c; }
    if (strchr(s, ' ') || has_jp(s, 0xffffff)) { const char *m = made(s); if (m != s) return m; }
    if (L > 1 && (k = ecmp('u', s)) >= 0) return g_e[k].ja;
    return s;
}

/* 読み込みの直後に、表示する英文の欄だけを訳に替える（照合に使う英文の欄は別にあり、そのまま） */
static void *o_ui, *o_sp;
static void __cdecl patch(uint8_t *t, int u)
{
    uint8_t *r = *(uint8_t **)(t + (u ? 0x20 : 0x14)); int n = *(int *)(t + (u ? 0x24 : 0x18)), i, a = 0, x = 0;
    for (i = 0; r && i < n; i++, r += u ? 8 : 0x20) { char **p = (char **)(r + (u ? 4 : 0x1c)), *j; if (*p && **p) { j = find(u, i, *p); if (j) { *p = j; a++; } else { x++; glog("no %s %d %s", u ? "ui" : "speech", i, *p); } } }
    glog("%s %d/%d (none %d)", u ? "ui" : "speech", a, n, x);
}
static __declspec(naked) void h_ui(void)        /* ecx=管理, stdcall 2 引数 */
{
    __asm {
        push ecx
        push dword ptr [esp + 12]
        push dword ptr [esp + 12]
        call o_ui
        pop ecx
        push eax
        push 1
        push ecx
        call patch
        add esp, 8
        pop eax
        ret 8
    }
}
static __declspec(naked) void h_sp(void)        /* ecx=管理 */
{
    __asm {
        push ecx
        call o_sp
        pop ecx
        push eax
        push 0
        push ecx
        call patch
        add esp, 8
        pop eax
        ret
    }
}
int text_init(void)
{
    int i; InitializeCriticalSection(&g_mcs); if (!load()) return 0;
    for (i = 0; i < NVERB; i++) g_vja[i] = ui(g_verb[i].en);
    return hook(S_LOADUI, h_ui, &o_ui) && hook(S_LOADSP, h_sp, &o_sp);
}
