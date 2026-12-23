/* The Curse of Monkey Island 日本語化 DLL（winmm.dll の代理。ゲームの本体は ScummVM）
 *  ゲームのファイルは書き換えない。DLL を消せば英語に戻る。
 */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#define CMJP_SIGS_TABLE
#include "cmjp.h"
#include "minhook/include/MinHook.h"

void proxy_init(void);

char g_dir[MAX_PATH];
char g_exedir[MAX_PATH];

#ifdef CMJP_TEST
static FILE *g_log;
static CRITICAL_SECTION g_logcs; static char g_log_en[MAX_PATH];
void glog(const char *fmt, ...)
{
    va_list ap;
    EnterCriticalSection(&g_logcs);
    if (!g_log) {
        char p[MAX_PATH]; sprintf(p, "%scmjp.log", g_dir);
        g_log = fopen(p, "w");
    }
    if (g_log) {
        va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
        fputc('\n', g_log); fflush(g_log);
    }
    LeaveCriticalSection(&g_logcs);
}
#endif

static void wr_mem(uint32_t a, const void *p, int n)
{
    DWORD old;
    VirtualProtect((void *)a, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void *)a, p, n);
    VirtualProtect((void *)a, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)a, n);
}

/* exe の IAT を書き換える */
int iat_hook(HMODULE mod, const char *dll, const char *fn, void *nf, void **old)
{
    uint8_t *b = (uint8_t *)mod;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_DATA_DIRECTORY dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + dd.VirtualAddress);
    for (; d->Name; d++) {
        IMAGE_THUNK_DATA *ot, *t;
        if (_stricmp((char *)(b + d->Name), dll)) continue;
        ot = (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk);
        t = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        for (; ot->u1.AddressOfData; ot++, t++) {
            IMAGE_IMPORT_BY_NAME *ibn;
            if (IMAGE_SNAP_BY_ORDINAL(ot->u1.Ordinal)) continue;
            ibn = (IMAGE_IMPORT_BY_NAME *)(b + ot->u1.AddressOfData);
            if (strcmp((char *)ibn->Name, fn)) continue;
            if (old) *old = (void *)t->u1.Function;
            { uint32_t v = (uint32_t)nf; wr_mem((uint32_t)&t->u1.Function, &v, 4); }
            return 1;
        }
    }
    return 0;
}

/* ---- 検索式の位置決め ---- */
uint32_t g_addr[S_COUNT];
static uint32_t g_text_lo, g_text_hi;

/* "8b 54 ?? ..." を .text から探す。一致がちょうど 1 か所なら種類に応じた位置、なければ 0 */
static uint32_t sig_find(const Sig *g)
{
    uint8_t b[160], m[160]; int n = 0, hits = 0, k = -1, i; const char *p = g->pat; uint32_t a, hit = 0, r;
    while (*p && n < 160) {
        if (*p == ' ') { p++; continue; }
        if (p[0] == '?') { b[n] = 0; m[n++] = 0; p += 2; continue; }
        { char h[3]; h[0] = p[0]; h[1] = p[1]; h[2] = 0; b[n] = (uint8_t)strtoul(h, 0, 16); m[n++] = 1; p += 2; }
    }
    for (i = 0; i < n; i++) if (m[i]) { k = i; break; }
    if (k < 0) return 0;
    for (a = g_text_lo; a + n <= g_text_hi; a++) {
        const uint8_t *c = (const uint8_t *)a;
        if (c[k] != b[k]) continue;
        for (i = 0; i < n; i++) if (m[i] && c[i] != b[i]) break;
        if (i < n) continue;
        if (++hits > 1) break;
        hit = a;
    }
    if (hits != 1) { glog("sig %s: %d hits", g->name, hits); return 0; }
    r = hit + g->off;
    if (g->kind == 1) return *(uint32_t *)r;
    if (g->kind == 2) {
        if (*(uint8_t *)r != 0xe8) return 0;
        r = r + 5 + *(int32_t *)(r + 1);
        return (r >= g_text_lo && r < g_text_hi) ? r : 0;
    }
    return r;
}

/* 必要な位置をすべて求める。1 つでも見つからなければ 0（パッチを入れない） */
static int resolve(void)
{
    HMODULE exe = GetModuleHandleA(0);
    IMAGE_NT_HEADERS *h = (IMAGE_NT_HEADERS *)((char *)exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(h);
    int i, ok = 1;
    for (i = 0; i < h->FileHeader.NumberOfSections; i++)
        if (!strncmp((char *)sec[i].Name, ".text", 8)) { g_text_lo = (uint32_t)exe + sec[i].VirtualAddress; g_text_hi = g_text_lo + sec[i].Misc.VirtualSize; }
    if (!g_text_lo) return 0;
    for (i = 0; i < S_COUNT; i++) {
        g_addr[i] = sig_find(&g_sigs[i]);
        glog("sig %-11s %08x", g_sigs[i].name, g_addr[i]);
        if (!g_addr[i] && i != S_GUI) ok = 0;
    }
    return ok;
}

uint8_t *read_file(const char *name, DWORD *n)
{
    char p[MAX_PATH]; HANDLE h; uint8_t *b; DWORD k = 0;
    _snprintf(p, sizeof p, "%s%s", g_dir, name); p[MAX_PATH - 1] = 0;
    h = CreateFileA(p, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    *n = GetFileSize(h, 0); b = (uint8_t *)malloc(*n + 4);
    if (b && (!ReadFile(h, b, *n, &k, 0) || k != *n)) { free(b); b = 0; }
    CloseHandle(h);
    if (b) memset(b + *n, 0, 4);
    return b;
}

int hook(int sig, void *fn, void **old)
{
    int r = MH_CreateHook((void *)g_addr[sig], fn, old);
    if (r != MH_OK) glog("hook %d: %d", sig, r);
    return r == MH_OK;
}

/* 設定は monkey3.ini の写し（monkey3_jp.ini）を使う。初めは字幕を入にする。元の設定ファイルには触らない */
typedef void *(__cdecl *FO_t)(const char *, const char *); static FO_t o_fo;
static void *__cdecl h_fo(const char *n, const char *m)
{
    int k = n ? (int)strlen(n) : 0; char p[MAX_PATH + 16];
    if (k >= 11 && k < MAX_PATH && !_stricmp(n + k - 11, "monkey3.ini")) {
        sprintf(p, "%.*s_jp.ini", k - 4, n);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) {
            FILE *i = fopen(n, "rb"), *o = i ? fopen(p, "wb") : 0; char l[1024];
            while (o && fgets(l, sizeof l, i)) fputs(!strncmp(l, "subtitles=", 10) ? "subtitles=true\r\n" : l, o);
            if (o) fclose(o); if (i) fclose(i);
            if (!o) return o_fo(n, m);
        }
        glog("ini %s (%s)", p, m); return o_fo(p, m);
    }
    return o_fo(n, m);
}

static void init(void)
{
    char *p; HMODULE exe = GetModuleHandleA(0);
    GetModuleFileNameA(exe, g_exedir, MAX_PATH - 16);
    p = strrchr(g_exedir, '\\'); if (!p) return;
    if (_stricmp(p + 1, "scummvm.exe")) return;
    p[1] = 0; sprintf(g_dir, "%sMI3_JP\\", g_exedir);
    if (MH_Initialize() != MH_OK) return;
#ifdef CMJP_TEST
    test_init();
    sprintf(g_log_en, "%sen.on", g_dir); if (GetFileAttributesA(g_log_en) != INVALID_FILE_ATTRIBUTES) { glog("english"); return; }
#endif
    if (resolve() && text_init() && draw_init()) { gui_init(); iat_hook(exe, "msvcrt.dll", "fopen", h_fo, (void **)&o_fo); MH_EnableHook(MH_ALL_HOOKS); glog("hooks on"); } else glog("init failed");
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
#ifdef CMJP_TEST
        InitializeCriticalSection(&g_logcs);
#endif
        proxy_init(); init();
    }
    return TRUE;
}
