/* テスト版だけの機能（CMJP_TEST）
 *  MI3_JP\cmd.txt の命令を実行する: shot 名前 / click x y / rclick x y / hold x y ms / move x y / key 記号 [修飾] / wait ms / speed n
 *  入力は SDL の事象を差し込む。撮影は SDL_UpdateTexture に渡る画面から取る。全画面にはしない
 */
#ifdef CMJP_TEST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmjp.h"
static CRITICAL_SECTION g_cs; static uint8_t g_q[256][56]; static volatile LONG g_qr, g_qw; static volatile LONG g_req; static char g_name[MAX_PATH];
static volatile int g_spd = 1, g_mx = 320, g_my = 240, g_btn; static HMODULE g_sdl;
static void push(const void *e) { EnterCriticalSection(&g_cs); memcpy(g_q[g_qw & 255], e, 56); g_qw++; LeaveCriticalSection(&g_cs); }
static void mouse(int type, int b) { uint32_t e[14] = { 0 }; e[0] = type; e[2] = 1; if (type == 0x400) { e[4] = 0; e[5] = g_mx; e[6] = g_my; } else { ((uint8_t *)e)[16] = (uint8_t)b; ((uint8_t *)e)[17] = type == 0x401; ((uint8_t *)e)[18] = 1; e[5] = g_mx; e[6] = g_my; } push(e); }
static void key(int sym, int down, int mod) { uint32_t e[14] = { 0 }; e[0] = down ? 0x300 : 0x301; e[2] = 1; ((uint8_t *)e)[12] = (uint8_t)down; e[4] = sym & 0x40000000 ? sym & 0xffff : sym >= 'a' && sym <= 'z' ? sym - 'a' + 4 : sym == 13 ? 40 : sym == 27 ? 41 : sym == ' ' ? 44 : sym == '.' ? 55 : 0; e[5] = sym; ((uint16_t *)e)[12] = (uint16_t)mod; push(e); }
typedef int(__cdecl *PE_t)(void *); static PE_t o_pe;
static int __cdecl h_pe(void *e)
{
    if (e && g_qr != g_qw) { EnterCriticalSection(&g_cs); memcpy(e, g_q[g_qr & 255], 56); g_qr++; LeaveCriticalSection(&g_cs); return 1; }
    for (;;) { uint8_t b[56]; int r = o_pe(e ? b : 0); if (!r || !e) return r; if (*(uint32_t *)b >= 0x300 && *(uint32_t *)b < 0x500) continue; memcpy(e, b, 56); return r; }
}
static volatile int g_mod; static int __cdecl h_mod(void) { return g_mod; }
static uint32_t __cdecl h_ms(int *x, int *y) { if (x) *x = g_mx; if (y) *y = g_my; return g_btn; }
static void __cdecl h_warp(void *w, int x, int y) { g_mx = x; g_my = y; }
typedef void *(__cdecl *CW_t)(const char *, int, int, int, int, uint32_t); static CW_t o_cw;
static void *__cdecl h_cw(const char *t, int x, int y, int w, int h, uint32_t f) { void *r; char n[64]; sprintf(n, "CMJP-TEST %u", GetCurrentProcessId()); f &= ~0x1001u; r = o_cw(n, x, y, w, h, f); glog("window %dx%d %x -> %p", w, h, f, r); return r; }
static int __cdecl h_fs(void *w, uint32_t f) { return 0; }
typedef int(__cdecl *UT_t)(void *, const void *, const void *, int); static UT_t o_ut;
typedef int(__cdecl *QT_t)(void *, uint32_t *, int *, int *, int *);
static int __cdecl h_ut(void *t, const void *r, const void *px, int pitch)
{
    if (g_req && !r) {
        uint32_t fmt = 0; int ac, w = 0, h = 0, x, y; FILE *f; BITMAPFILEHEADER fh = { 0 }; BITMAPINFOHEADER bi = { 0 };
        ((QT_t)GetProcAddress(g_sdl, "SDL_QueryTexture"))(t, &fmt, &ac, &w, &h);
        if ((f = fopen(g_name, "wb"))) {
            int bpp = (fmt >> 0) & 0xff; uint8_t *o = (uint8_t *)malloc(w * 3 + 4); int st = (w * 3 + 3) & ~3;
            bi.biSize = 40; bi.biWidth = w; bi.biHeight = -h; bi.biPlanes = 1; bi.biBitCount = 24; fh.bfType = 0x4d42; fh.bfOffBits = 54; fh.bfSize = 54 + st * h;
            fwrite(&fh, 14, 1, f); fwrite(&bi, 40, 1, f);
            for (y = 0; y < h; y++) {
                const uint8_t *p = (const uint8_t *)px + y * pitch;
                for (x = 0; x < w; x++) if (bpp == 2) { int v = ((uint16_t *)p)[x]; if (fmt == 0x15151002) { o[x * 3] = (uint8_t)((v & 31) << 3); o[x * 3 + 1] = (uint8_t)((v >> 5 & 63) << 2); o[x * 3 + 2] = (uint8_t)((v >> 11) << 3); } else { o[x * 3] = (uint8_t)((v & 31) << 3); o[x * 3 + 1] = (uint8_t)((v >> 5 & 31) << 3); o[x * 3 + 2] = (uint8_t)((v >> 10 & 31) << 3); } } else memcpy(o + x * 3, p + x * 4, 3);
                fwrite(o, st, 1, f);
            }
            free(o); fclose(f);
        }
        g_req = 0;
    }
    return o_ut(t, r, px, pitch);
}
typedef uint32_t(__cdecl *GT_t)(void); static GT_t o_gt; static uint32_t g_r0, g_f0;
static uint32_t __cdecl h_gt(void) { uint32_t r = o_gt(), v; EnterCriticalSection(&g_cs); g_f0 += (r - g_r0) * g_spd; g_r0 = r; v = g_f0; LeaveCriticalSection(&g_cs); return v; }
typedef void(__cdecl *DL_t)(uint32_t); static DL_t o_dl;
static void __cdecl h_dl(uint32_t n) { o_dl(n / g_spd); }

static volatile LONG g_new; static uint32_t g_seen[1 << 16];
void test_rec(const char *tag, const char *s)
{
    static FILE *f; uint32_t h = 2166136261u; const char *p; char u[1300]; int k, n = 0;
    for (p = tag; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    for (p = s; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    if (!*s || g_seen[h >> 16] == h) return; g_seen[h >> 16] = h;
    if (*tag == 'S' || *tag == 'C') g_new = 1;
    if (!f) { char nn[MAX_PATH]; sprintf(nn, "%sdrawn.txt", g_dir); f = fopen(nn, "ab"); }
    if (!f) return;
    for (k = 0; s[k] && n < 1200; k++) { uint8_t c = (uint8_t)s[k]; if (c == 0xff) n += sprintf(u + n, "{FF%02x}", (uint8_t)s[++k]); else if (c < 32 && c != 9) n += sprintf(u + n, "{%02x}", c); else u[n++] = (char)c; } u[n] = 0;
    fprintf(f, "%s\t%s\n", tag, u); fflush(f);
}
static DWORD WINAPI th(LPVOID x)
{
    char p[MAX_PATH], d[MAX_PATH]; sprintf(p, "%scmd.txt", g_dir); sprintf(d, "%scmd.done", g_dir);
    for (;;) {
        FILE *f; char l[512]; Sleep(20);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES || !(f = fopen(p, "r"))) continue;
        while (fgets(l, sizeof l, f)) {
            char c[32] = "", a[256] = ""; int n = 0, m = 0; sscanf(l, "%31s %255s %d %d", c, a, &n, &m);
            if (!strcmp(c, "shot")) { int i; sprintf(g_name, "%scapture\\%s.bmp", g_dir, a); g_req = 1; for (i = 0; i < 100 && g_req; i++) { if (i % 10 == 5) { mouse(0x400, 0); } Sleep(20); } if (g_req) glog("shot timeout"); }
            else if (!strcmp(c, "auto")) {        /* auto 名前 ms [間]: 新しい文が出るたびに撮る */
                DWORD t0 = GetTickCount(), q = m ? m : 350; int i = 0, j; g_new = 0;
                while (GetTickCount() - t0 < (DWORD)n) { if (!g_new) { Sleep(20); continue; } Sleep(q); g_new = 0; sprintf(g_name, "%scapture\\%s%02d.bmp", g_dir, a, i++); g_req = 1; for (j = 0; j < 60 && g_req; j++) Sleep(20); }
            }
            else if (!strcmp(c, "move")) { g_mx = atoi(a); g_my = n; mouse(0x400, 0); Sleep(60); }
            else if (!strcmp(c, "click") || !strcmp(c, "rclick")) { int b = *c == 'r' ? 3 : 1; g_mx = atoi(a); g_my = n; mouse(0x400, 0); Sleep(80); g_btn = b == 3 ? 4 : 1; mouse(0x401, b); Sleep(m ? m : 80); g_btn = 0; mouse(0x402, b); Sleep(60); }
            else if (!strcmp(c, "down")) { g_mx = atoi(a); g_my = n; mouse(0x400, 0); Sleep(80); g_btn = 1; mouse(0x401, 1); Sleep(60); }
            else if (!strcmp(c, "up")) { g_mx = atoi(a); g_my = n; mouse(0x400, 0); Sleep(80); g_btn = 0; mouse(0x402, 1); Sleep(60); }
            else if (!strcmp(c, "key")) { int s = a[1] ? strtol(a, 0, 0) : a[0]; g_mod = n; key(s, 1, n); Sleep(90); key(s, 0, n); Sleep(60); g_mod = 0; }
            else if (!strcmp(c, "wait")) Sleep(atoi(a));
            else if (!strcmp(c, "speed")) { h_gt(); g_spd = atoi(a); if (g_spd < 1) g_spd = 1; }
        }
        fclose(f); remove(p); f = fopen(d, "w"); if (f) fclose(f);
    }
}
static LONG WINAPI veh(EXCEPTION_POINTERS *x)
{
    static int n; CONTEXT *c = x->ContextRecord; uint32_t *sp = (uint32_t *)c->Esp; int i; char u[400]; int k = 0;
    if (x->ExceptionRecord->ExceptionCode != 0xc0000005 || n++) return 0;
    for (i = 0; i < 400 && k < 300; i++) if (!IsBadReadPtr(sp + i, 4) && sp[i] > 0x401000 && sp[i] < 0x15a0000) k += sprintf(u + k, "%x ", sp[i]);
    glog("AV eip %x addr %x eax %x ecx %x edx %x esi %x edi %x dll %p | %s", c->Eip, x->ExceptionRecord->ExceptionInformation[1], c->Eax, c->Ecx, c->Edx, c->Esi, c->Edi, GetModuleHandleA("winmm.dll"), u); return 0;
}
void test_init(void)
{
    AddVectoredExceptionHandler(1, veh);
    HMODULE e = GetModuleHandleA(0); g_sdl = GetModuleHandleA("SDL2.dll"); InitializeCriticalSection(&g_cs);
    iat_hook(e, "SDL2.dll", "SDL_PollEvent", h_pe, (void **)&o_pe); iat_hook(e, "SDL2.dll", "SDL_GetMouseState", h_ms, 0); iat_hook(e, "SDL2.dll", "SDL_WarpMouseInWindow", h_warp, 0);
    iat_hook(e, "SDL2.dll", "SDL_GetModState", h_mod, 0);
    iat_hook(e, "SDL2.dll", "SDL_CreateWindow", h_cw, (void **)&o_cw); iat_hook(e, "SDL2.dll", "SDL_SetWindowFullscreen", h_fs, 0);
    iat_hook(e, "SDL2.dll", "SDL_UpdateTexture", h_ut, (void **)&o_ut); iat_hook(e, "SDL2.dll", "SDL_GetTicks", h_gt, (void **)&o_gt); iat_hook(e, "SDL2.dll", "SDL_Delay", h_dl, (void **)&o_dl);
    CreateThread(0, 0, th, 0, 0, 0);
}
#endif
