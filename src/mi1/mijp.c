/* The Secret of Monkey Island: Special Edition 日本語化 DLL（XINPUT1_3.dll の代理）
 *  ゲームのファイルは書き換えない。DLL を消せば英語に戻る。
 */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#define MIJP_SIGS_TABLE
#include "mijp.h"
#include "minhook/include/MinHook.h"

void proxy_init(void);

char g_dir[MAX_PATH];
char g_gamedir[MAX_PATH];

#ifdef MIJP_TEST
static FILE *g_log;
static CRITICAL_SECTION g_logcs;
void glog(const char *fmt, ...)
{
    va_list ap;
    EnterCriticalSection(&g_logcs);
    if (!g_log) {
        char p[MAX_PATH]; sprintf(p, "%smijp.log", g_dir);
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
    g_addr[0] = sig_find(&g_sigs[0]); if (!g_addr[0]) return 0;      /* まだ復号前 */
    for (i = 0; i < S_COUNT; i++) {
        g_addr[i] = sig_find(&g_sigs[i]);
        glog("sig %-11s %08x", g_sigs[i].name, g_addr[i]);
        if (!g_addr[i]) ok = 0;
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

/* .text は起動後に Steam の処理が復号するので、ゲーム本体が最初に呼ぶ時刻の関数を足がかりに、
   復号済みになってから一度だけフックを入れる */
typedef void(WINAPI *TF_t)(LPFILETIME); static TF_t o_tf;
typedef BOOL(WINAPI *PC_t)(LARGE_INTEGER *); static PC_t o_pc;
static volatile LONG g_state;       /* 0=待ち 1=作業中 2=済み */
static void ready(void)
{
    if (g_state || InterlockedCompareExchange(&g_state, 1, 0)) return;
    if (!resolve()) { g_state = 0; return; }
#ifdef MIJP_TEST
    { char p[MAX_PATH]; sprintf(p, "%sen.on", g_dir); if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) { glog("english"); g_state = 2; return; } }
#endif
    if (text_init() && draw_init()) { MH_EnableHook(MH_ALL_HOOKS); glog("hooks on"); } else glog("init failed");
    g_state = 2;
}
static void WINAPI h_tf(LPFILETIME t) { ready(); o_tf(t); }
#ifdef MIJP_TEST            /* 早送り: 時計を何倍かで進める */
static volatile int g_spd = 1; static CRITICAL_SECTION g_spcs; static LONGLONG g_r0, g_f0; static DWORD g_tr, g_tf;
typedef DWORD(WINAPI *TC_t)(void); static TC_t o_tc;
static BOOL WINAPI h_pc(LARGE_INTEGER *t)
{ LONGLONG r; ready(); if (!o_pc(t)) return 0; EnterCriticalSection(&g_spcs); r = t->QuadPart; if (!g_r0) g_r0 = g_f0 = r; g_f0 += (r - g_r0) * g_spd; g_r0 = r; t->QuadPart = g_f0; LeaveCriticalSection(&g_spcs); return 1; }
static DWORD WINAPI h_tc(void) { DWORD r = o_tc(); EnterCriticalSection(&g_spcs); if (!g_tr) g_tr = g_tf = r; g_tf += (r - g_tr) * g_spd; g_tr = r; r = g_tf; LeaveCriticalSection(&g_spcs); return r; }
void set_speed(int n) { LARGE_INTEGER t; h_pc(&t); if (o_tc) h_tc(); g_spd = n < 1 ? 1 : n; }
#else
static BOOL WINAPI h_pc(LARGE_INTEGER *t) { ready(); return o_pc(t); }
#endif

static void init(void)
{
    char *p; HMODULE exe = GetModuleHandleA(0);
    GetModuleFileNameA(exe, g_gamedir, MAX_PATH - 16);
    p = strrchr(g_gamedir, '\\'); if (!p) return;
    if (_stricmp(p + 1, "MISE.exe")) return;
    p[1] = 0; sprintf(g_dir, "%sMI1_JP\\", g_gamedir);
    if (MH_Initialize() != MH_OK) return;
#ifdef MIJP_TEST
    InitializeCriticalSection(&g_spcs); iat_hook(exe, "kernel32.dll", "GetTickCount", h_tc, (void **)&o_tc);
#endif
    iat_hook(exe, "kernel32.dll", "GetSystemTimeAsFileTime", h_tf, (void **)&o_tf);
    iat_hook(exe, "kernel32.dll", "QueryPerformanceCounter", h_pc, (void **)&o_pc);
    img_init("Monkey1.pak");
#ifdef MIJP_TEST
    test_init();
#endif
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r)
{
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
#ifdef MIJP_TEST
        InitializeCriticalSection(&g_logcs);
#endif
        proxy_init(); init();
    }
    return TRUE;
}
