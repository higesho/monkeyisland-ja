/* テスト版だけの機能（EMJP_TEST）
 *  MI4_JP\cmd.txt の命令を実行する: shot 名前 / key 仮想キー [ms] / down / up / text 文字 / wait ms / speed n / auto 名前 ms 間
 *  キーは DirectInput の状態と窓の知らせの両方に差し込む。画面の設定・マウス・前面の窓には触らない。音は出さない
 */
#ifdef EMJP_TEST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emjp.h"
#include <GL/gl.h>
#pragma comment(lib, "opengl32.lib")
static uint8_t g_key[256]; static volatile LONG g_req, g_new; static char g_name[MAX_PATH]; static volatile int g_spd = 1; static HWND g_wnd; static int g_w = 640, g_h = 480;
static CRITICAL_SECTION g_cs; static struct { uint32_t ofs, data; } g_ev[256]; static volatile unsigned g_er, g_ew; static struct { UINT m; WPARAM w; LPARAM l; } g_ms[256]; static volatile unsigned g_mr, g_mw;
#define SL(p, i) (*(void ***)(p))[i]
static void slot(void *o, int i, void *nf, void **old) { void **v = *(void ***)o; DWORD p; if (v[i] == nf) return; *old = v[i]; VirtualProtect(v + i, 4, PAGE_EXECUTE_READWRITE, &p); v[i] = nf; }
/* ---- DirectInput ---- */
typedef HRESULT(__stdcall *GS_t)(void *, DWORD, void *); static GS_t o_gs;
static HRESULT __stdcall h_gs(void *t, DWORD n, void *p) { if (n == 256) { memcpy(p, g_key, 256); return 0; } memset(p, 0, n); return 0; }
typedef HRESULT(__stdcall *GD_t)(void *, DWORD, uint8_t *, DWORD *, DWORD); static GD_t o_gd; static void *g_kbd;
static HRESULT __stdcall h_gd(void *t, DWORD sz, uint8_t *o, DWORD *n, DWORD f)
{
    DWORD m = *n, k = 0; static DWORD seq;
    if (t == g_kbd || !g_kbd) while (k < m && g_er != g_ew) { if (o) { DWORD *d = (DWORD *)(o + k * sz); memset(d, 0, sz); d[0] = g_ev[g_er & 255].ofs; d[1] = g_ev[g_er & 255].data; d[2] = GetTickCount(); d[3] = ++seq; } g_er++; k++; }
    *n = k; return 0;
}
static HRESULT __stdcall h_acq(void *t) { return 0; }
static HRESULT __stdcall h_coop(void *t, HWND w, DWORD f) { return 0; }
typedef HRESULT(__stdcall *CD_t)(void *, const GUID *, void **, void *); static CD_t o_cd;
static HRESULT __stdcall h_cd(void *t, const GUID *g, void **o, void *u)
{
    HRESULT r = o_cd(t, g, o, u); void *x; glog("CreateDevice %08x -> %x", g->Data1, r);
    if (!r) { if (g->Data1 == 0x6F1D2B61) g_kbd = *o; slot(*o, 7, h_acq, &x); slot(*o, 9, h_gs, (void **)&o_gs); slot(*o, 10, h_gd, (void **)&o_gd); slot(*o, 13, h_coop, &x); }
    return r;
}
typedef HRESULT(__stdcall *DI_t)(HINSTANCE, DWORD, void **, void *); static DI_t o_di;
static HRESULT __stdcall h_di(HINSTANCE h, DWORD v, void **o, void *u) { HRESULT r = o_di(h, v, o, u); glog("DirectInput %x", r); if (!r) slot(*o, 3, h_cd, (void **)&o_cd); return r; }
/* ---- 窓 ---- */
typedef HWND(__stdcall *CWE_t)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID); static CWE_t o_cwe;
static HWND __stdcall h_cwe(DWORD ex, LPCSTR c, LPCSTR t, DWORD st, int x, int y, int w, int h, HWND p, HMENU m, HINSTANCE i, LPVOID l) { HWND r = o_cwe(ex & ~8u, c, t, st, x, y, w, h, p, m, i, l); g_wnd = r; glog("window %s %dx%d %x -> %p", t, w, h, st, r); return r; }
static LONG __stdcall h_cds(DEVMODEA *d, DWORD f) { glog("ChangeDisplaySettings %d x %d", d ? d->dmPelsWidth : 0, d ? d->dmPelsHeight : 0); return 0; }
static BOOL __stdcall h_1(HWND w) { return 1; }
static BOOL __stdcall h_scp(int x, int y) { return 1; }
static BOOL __stdcall h_gam(HDC d, void *p) { return 1; }
typedef BOOL(__stdcall *PM_t)(MSG *, HWND, UINT, UINT, UINT); static PM_t o_pm;
static BOOL __stdcall h_pm(MSG *m, HWND w, UINT a, UINT b, UINT f)
{
    if (g_mr != g_mw) { memset(m, 0, sizeof *m); m->hwnd = g_wnd; m->message = g_ms[g_mr & 255].m; m->wParam = g_ms[g_mr & 255].w; m->lParam = g_ms[g_mr & 255].l; m->time = GetTickCount(); if (f & PM_REMOVE) g_mr++; return 1; }
    for (;;) { BOOL r = o_pm(m, w, a, b, f); if (r && (m->message == WM_ACTIVATEAPP || m->message == WM_KILLFOCUS)) { if (!(f & PM_REMOVE)) o_pm(m, w, m->message, m->message, PM_REMOVE); continue; } return r; }
}
static int __stdcall h_mb(HWND w, LPCSTR t, LPCSTR c, UINT f) { glog("MessageBox %s: %s", c, t);
    { uint32_t i, k, B, n = *(uint32_t *)0x4fb60c; for (i = 0; i < n && i < 4; i++) { B = 0x4d9f94 + i * 0x42c0; glog("dev %d guid %x flags %x hw %x win %x modes %d", i, *(uint32_t *)B, *(uint32_t *)(B - 0x94), *(uint32_t *)(B - 4), *(uint32_t *)(B + 0x41a0), *(uint32_t *)(B + 0x4198)); for (k = 0; k < *(uint32_t *)(B + 0x4198) && k < 6; k++) glog(" mode %d %d %d", *(uint32_t *)(B + 0x3a0 + k * 0x7c), *(uint32_t *)(B + 0x3a4 + k * 0x7c), *(uint32_t *)(B + 0x3ec + k * 0x7c)); } }
    return IDOK; }
/* ---- 音 ---- */
static void __stdcall h_n2(void *a, int b) { }
static int g_d3d;
/* ---- 登録情報（まだ無いとき、Steam の導入の値を仮に返す） ---- */
#define FAKE ((HKEY)0x5a5a5a)
typedef LONG(__stdcall *RO_t)(HKEY, LPCSTR, DWORD, REGSAM, HKEY *); static RO_t o_ro;
static LONG __stdcall h_ro(HKEY k, LPCSTR s, DWORD o, REGSAM m, HKEY *r) { if (s && strstr(s, "Monkey4")) { *r = FAKE; return 0; } return o_ro(k, s, o, m, r); }
typedef LONG(__stdcall *RQ_t)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD); static RQ_t o_rq;
static LONG __stdcall h_rq(HKEY k, LPCSTR n, LPDWORD r, LPDWORD ty, LPBYTE d, LPDWORD cb)
{
    static const char *S[][2] = { { "CD Path", "." }, { "JoystickID", "1" }, { "SoundCard", "TRUE" }, { "GUID", "{00000000-0000-0000-0000-000000000000}" }, { "Analyze Path", ".\\SysCheck.exe" }, { "Source Dir", 0 }, { "Source Path", 0 }, { "Install Path", 0 } };
    static const struct { const char *n; DWORD v; } W[] = { { "OpenGL", 1 }, { "Installed", 2 }, { "InstallType", 0 }, { "Magic", 599924 }, { "Registration", 2 } }; int i;
    if (k != FAKE) return o_rq(k, n, r, ty, d, cb);
    glog("reg %s", n);
    for (i = 0; i < 8; i++) if (!_stricmp(n, S[i][0])) { const char *v = S[i][1] ? S[i][1] : g_exedir; DWORD z = (DWORD)strlen(v) + 1; if (ty) *ty = REG_SZ; if (d && cb && *cb >= z) memcpy(d, v, z); if (cb) *cb = z; return 0; }
    for (i = 0; i < 5; i++) if (!_stricmp(n, W[i].n)) { if (ty) *ty = REG_DWORD; if (d) *(DWORD *)d = g_d3d && !i ? 0 : W[i].v; if (cb) *cb = 4; return 0; }
    return 2;
}
typedef LONG(__stdcall *RC_t)(HKEY); static RC_t o_rc; static LONG __stdcall h_rc(HKEY k) { return k == FAKE ? 0 : o_rc(k); }
/* ---- 撮影 ---- */
typedef BOOL(__stdcall *SB_t)(HDC); static SB_t o_sb;
static char g_lua[500]; static volatile LONG g_luaq;
static void run_lua(void) { if (g_luaq) { int r = ((int(__cdecl *)(const char *))0x442320)(g_lua); glog("lua %s -> %d", g_lua, r); g_luaq = 0; } }
/* ---- Direct3D（MI4_JP\\d3d.on があるとき。窓モードだけ。画面の設定は変えない） ---- */
static int g_d3d;
static HRESULT __stdcall h_dm(void *t, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) { glog("SetDisplayMode %d %d %d", a, b, c); return 0; }
typedef HRESULT(__stdcall *SC_t)(void *, HWND, DWORD); static SC_t o_sc;
static HRESULT __stdcall h_sc(void *t, HWND w, DWORD f) { glog("SetCooperativeLevel %x", f); return o_sc(t, w, 8); }
typedef HRESULT(__stdcall *BLT_t)(void *, RECT *, void *, RECT *, DWORD, void *); static BLT_t o_blt; static void *g_prim;
static HRESULT __stdcall h_blt(void *t, RECT *dr, void *s, RECT *sr, DWORD f, void *fx)
{
    HDC dc;
    if (t == g_prim && s) {
        run_lua();
        if (g_req && !((HRESULT(__stdcall *)(void *, HDC *))SL(s, 17))(s, &dc)) {
            BITMAPFILEHEADER fh = { 0 }; BITMAPINFO bi = { 0 }; void *b; HDC m = CreateCompatibleDC(dc); HBITMAP bm; HGDIOBJ old; FILE *f2;
            bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 640; bi.bmiHeader.biHeight = 480; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 24;
            bm = CreateDIBSection(m, &bi, 0, &b, 0, 0); old = SelectObject(m, bm); BitBlt(m, 0, 0, 640, 480, dc, 0, 0, SRCCOPY); GdiFlush();
            fh.bfType = 0x4d42; fh.bfOffBits = 54; fh.bfSize = 54 + 1920 * 480; f2 = fopen(g_name, "wb"); if (f2) { fwrite(&fh, 14, 1, f2); fwrite(&bi, 40, 1, f2); fwrite(b, 1920 * 480, 1, f2); fclose(f2); }
            SelectObject(m, old); DeleteObject(bm); DeleteDC(m); ((HRESULT(__stdcall *)(void *, HDC))SL(s, 26))(s, dc); g_req = 0;
        }
        return 0;
    }
    return o_blt(t, dr, s, sr, f, fx);
}
typedef HRESULT(__stdcall *CS_t)(void *, DWORD *, void **, void *); static CS_t o_cs;
static HRESULT __stdcall h_cs(void *t, DWORD *d, void **o, void *u) { HRESULT r = o_cs(t, d, o, u); if (!r && (d[1] & 1) && (d[26] & 0x200)) { g_prim = *o; slot(*o, 5, h_blt, (void **)&o_blt); glog("primary %p", *o); } return r; }
typedef HRESULT(__stdcall *DDX_t)(void *, void **, const GUID *, void *); static DDX_t o_ddx;
static HRESULT __stdcall h_ddx(void *g, void **o, const GUID *i, void *u) { void *x; HRESULT r = o_ddx(g, o, i, u); glog("DirectDraw %x", r); if (!r) { slot(*o, 21, h_dm, &x); slot(*o, 20, h_sc, (void **)&o_sc); slot(*o, 6, h_cs, (void **)&o_cs); } return r; }
static BOOL __stdcall h_sb(HDC dc)
{
    run_lua();
    static int first = 1; GLint vp[4]; if (first) { first = 0; glGetIntegerv(GL_VIEWPORT, vp); glog("GL %s viewport %d %d", glGetString(GL_RENDERER), vp[2], vp[3]); }
    if (g_req) {
        BITMAPFILEHEADER fh = { 0 }; BITMAPINFOHEADER bi = { 0 }; int st = (g_w * 3 + 3) & ~3; uint8_t *b = (uint8_t *)malloc(st * g_h); FILE *f = fopen(g_name, "wb");
        glReadBuffer(GL_BACK); glPixelStorei(GL_PACK_ALIGNMENT, 4); glReadPixels(0, 0, g_w, g_h, 0x80e0, GL_UNSIGNED_BYTE, b);
        bi.biSize = 40; bi.biWidth = g_w; bi.biHeight = g_h; bi.biPlanes = 1; bi.biBitCount = 24; fh.bfType = 0x4d42; fh.bfOffBits = 54; fh.bfSize = 54 + st * g_h;
        if (f) { fwrite(&fh, 14, 1, f); fwrite(&bi, 40, 1, f); fwrite(b, st, g_h, f); fclose(f); } free(b); g_req = 0;
    }
    return o_sb(dc);
}
/* 動画の 1 コマ（写し先そのまま＋下の帯）を撮る */
void test_movie(const uint8_t *d, int pitch, int h, int fmt, int bpp, const uint32_t *band, int win)
{
    BITMAPFILEHEADER fh = { 0 }; BITMAPINFOHEADER bi = { 0 }; static uint8_t b[640 * 480 * 3]; int x, y; FILE *f;
    if (!g_req || !d) return; memset(b, 0, sizeof b);
    for (y = 0; y < 480; y++) for (x = 0; x < 640; x++) {
        uint8_t *o = b + (479 - y) * 1920 + x * 3; const uint8_t *s = d + y * pitch + x * bpp; int v;
        if (y < (win ? min(h, 450) : h) && pitch >= 640 * bpp) { if (bpp > 2) { o[0] = s[fmt & 1 ? 0 : 2]; o[1] = s[1]; o[2] = s[fmt & 1 ? 2 : 0]; } else { v = *(uint16_t *)s; if (fmt == 10) { o[0] = v << 3; o[1] = v >> 3 & 0xfc; o[2] = v >> 8 & 0xf8; } else { o[0] = v << 3; o[1] = v >> 2 & 0xf8; o[2] = v >> 7 & 0xf8; } } }
        else if (y >= 450 && band) { uint32_t c = band[(y - 450) * 640 + x]; int a = c >> 24; o[0] = (c & 255) * a / 255; o[1] = (c >> 8 & 255) * a / 255; o[2] = (c >> 16 & 255) * a / 255; }
    }
    bi.biSize = 40; bi.biWidth = 640; bi.biHeight = 480; bi.biPlanes = 1; bi.biBitCount = 24; fh.bfType = 0x4d42; fh.bfOffBits = 54; fh.bfSize = 54 + sizeof b;
    f = fopen(g_name, "wb"); if (f) { fwrite(&fh, 14, 1, f); fwrite(&bi, 40, 1, f); fwrite(b, sizeof b, 1, f); fclose(f); } g_req = 0;
}
typedef DWORD(__stdcall *TG_t)(void); static TG_t o_tg; static uint32_t g_r0, g_f0;
static DWORD __stdcall h_tg(void) { uint32_t r = o_tg(), v; EnterCriticalSection(&g_cs); if (!g_r0) g_r0 = g_f0 = r; g_f0 += (r - g_r0) * g_spd; g_r0 = r; v = g_f0; LeaveCriticalSection(&g_cs); return v; }

static uint32_t g_seen[1 << 16];
void test_rec(const char *tag, const char *s)
{
    static FILE *f; uint32_t h = 2166136261u; const char *p; char u[1300]; int k, n = 0;
    for (p = tag; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    for (p = s; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    if (!*s || g_seen[h >> 16] == h) return; g_seen[h >> 16] = h;
    if (*tag == 'B') g_new = 1;
    if (!f) { char nn[MAX_PATH]; sprintf(nn, "%sdrawn.txt", g_dir); f = fopen(nn, "ab"); }
    if (!f) return;
    for (k = 0; s[k] && n < 1200; k++) { uint8_t c = (uint8_t)s[k]; if (c < 32 && c != 9) n += sprintf(u + n, "{%02x}", c); else u[n++] = (char)c; } u[n] = 0;
    fprintf(f, "%u\t%s\t%s\n", GetTickCount(), tag, u); fflush(f);
}
static void msg(UINT m, WPARAM w, LPARAM l) { g_ms[g_mw & 255].m = m; g_ms[g_mw & 255].w = w; g_ms[g_mw & 255].l = l; g_mw++; }
static void key(int vk, int dn, int ch)
{
    int sc = MapVirtualKeyA(vk, 0), ext = (vk >= 0x21 && vk <= 0x28) || vk == 0x2d || vk == 0x2e, dik = sc | (ext ? 0x80 : 0);
    g_key[dik] = dn ? 0x80 : 0; g_ev[g_ew & 255].ofs = dik; g_ev[g_ew & 255].data = dn ? 0x80 : 0; g_ew++;
    msg(dn ? WM_KEYDOWN : WM_KEYUP, vk, 1 | sc << 16 | ext << 24 | (dn ? 0 : 0xc0000000)); (void)ch;
}
static int vkof(const char *a) { static const struct { const char *n; int v; } K[] = { { "up", 38 }, { "down", 40 }, { "left", 37 }, { "right", 39 }, { "enter", 13 }, { "esc", 27 }, { "space", 32 }, { "tab", 9 }, { "bs", 8 }, { "del", 46 }, { "ins", 45 }, { "home", 36 }, { "end", 35 }, { "pgup", 33 }, { "pgdn", 34 }, { "shift", 16 }, { "ctrl", 17 }, { "alt", 18 }, { "period", 190 } }; int i; for (i = 0; i < 19; i++) if (!strcmp(a, K[i].n)) return K[i].v; if ((*a == 'f' || *a == 'F') && a[1]) return 111 + atoi(a + 1); return a[1] ? strtol(a, 0, 0) : toupper(*a); }
static int chof(int v) { return v == 13 || v == 27 || v == 8 || v == 32 || v == 9 ? v : v >= 'A' && v <= 'Z' ? v + 32 : v >= '0' && v <= '9' ? v : 0; }
static void shot(const char *a) { int i; sprintf(g_name, "%scapture\\%s.bmp", g_dir, a); g_req = 1; for (i = 0; i < 150 && g_req; i++) Sleep(20); if (g_req) { g_req = 0; glog("shot timeout %s", a); } }
static DWORD WINAPI th(LPVOID x)
{
    char p[MAX_PATH], d[MAX_PATH]; sprintf(p, "%scmd.txt", g_dir); sprintf(d, "%scmd.done", g_dir);
    for (;;) {
        FILE *f; char l[512]; Sleep(20);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES || !(f = fopen(p, "r"))) continue;
        while (fgets(l, sizeof l, f)) {
            char c[32] = "", a[256] = ""; int n = 0, m = 0; sscanf(l, "%31s %255s %d %d", c, a, &n, &m);
            if (!strcmp(c, "lua")) { int i; char *q; strcpy(g_lua, l + 4); if ((q = strpbrk(g_lua, "\r\n"))) *q = 0; g_luaq = 1; for (i = 0; i < 200 && g_luaq; i++) Sleep(20); }
            else if (!strcmp(c, "shot")) shot(a);
            else if (!strcmp(c, "auto")) { DWORD t0 = GetTickCount(); int i = 0; char b[300]; g_new = 0; while (GetTickCount() - t0 < (DWORD)n) { if (!g_new) { Sleep(20); continue; } Sleep(m ? m : 300); g_new = 0; sprintf(b, "%s%02d", a, i++); shot(b); } }
            else if (!strcmp(c, "key")) { int v = vkof(a); key(v, 1, chof(v)); Sleep(n ? n : 90); key(v, 0, 0); Sleep(80); }
            else if (!strcmp(c, "down")) key(vkof(a), 1, 0);
            else if (!strcmp(c, "up")) key(vkof(a), 0, 0);
            else if (!strcmp(c, "text")) { int i; for (i = 0; a[i]; i++) { int v = toupper(a[i]); key(v, 1, 0); Sleep(60); key(v, 0, 0); Sleep(50); } }
            else if (!strcmp(c, "wait")) Sleep(atoi(a));
            else if (!strcmp(c, "speed")) { h_tg(); g_spd = max(1, atoi(a)); }
        }
        fclose(f); remove(p); f = fopen(d, "w"); if (f) fclose(f);
    }
}
static LONG WINAPI veh(EXCEPTION_POINTERS *x)
{
    static int n; CONTEXT *c = x->ContextRecord; uint32_t *sp = (uint32_t *)c->Esp; int i, k = 0; char u[400];
    if (x->ExceptionRecord->ExceptionCode != 0xc0000005 || n++ > 3) return 0;
    for (i = 0; i < 400 && k < 300; i++) if (!IsBadReadPtr(sp + i, 4) && sp[i] > 0x401000 && sp[i] < 0x4ac000) k += sprintf(u + k, "%x ", sp[i]);
    glog("AV eip %x addr %x eax %x ecx %x edx %x esi %x edi %x dll %p | %s", c->Eip, x->ExceptionRecord->ExceptionInformation[1], c->Eax, c->Ecx, c->Edx, c->Esi, c->Edi, GetModuleHandleA("dinput.dll"), u); return 0;
}
typedef HANDLE(__stdcall *CF_t)(LPCSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE); static CF_t o_cf;
static HANDLE __stdcall h_cf(LPCSTR n, DWORD a, DWORD s, void *sa, DWORD c, DWORD f, HANDLE t) { HANDLE r = o_cf(n, a, s, sa, c, f, t); test_rec(r == INVALID_HANDLE_VALUE ? "f" : "F", n); return r; }
void test_init(void)
{
    HMODULE e = GetModuleHandleA(0); InitializeCriticalSection(&g_cs); AddVectoredExceptionHandler(1, veh);
    iat_hook(e, "DINPUT.dll", "DirectInputCreateA", h_di, (void **)&o_di);
    iat_hook(e, "USER32.dll", "CreateWindowExA", h_cwe, (void **)&o_cwe); iat_hook(e, "USER32.dll", "ChangeDisplaySettingsA", h_cds, 0);
    iat_hook(e, "USER32.dll", "SetForegroundWindow", h_1, 0); iat_hook(e, "USER32.dll", "ClipCursor", h_1, 0); iat_hook(e, "USER32.dll", "SetCursorPos", h_scp, 0);
    iat_hook(e, "USER32.dll", "PeekMessageA", h_pm, (void **)&o_pm); iat_hook(e, "USER32.dll", "MessageBoxA", h_mb, 0); iat_hook(e, "GDI32.dll", "SetDeviceGammaRamp", h_gam, 0);
    iat_hook(e, "mss32.dll", "_AIL_set_digital_master_volume@8", h_n2, 0); iat_hook(e, "binkw32.dll", "_BinkSetVolume@8", h_n2, 0);
    { static const struct { const char *n; } V[] = { { "_AIL_set_sample_volume@8" }, { "_AIL_set_stream_volume@8" } }; int i; extern void __stdcall h_vol(void *, int); for (i = 0; i < 2; i++) iat_hook(e, "mss32.dll", V[i].n, h_vol, 0); }
    iat_hook(e, "ADVAPI32.dll", "RegOpenKeyExA", h_ro, (void **)&o_ro); iat_hook(e, "ADVAPI32.dll", "RegQueryValueExA", h_rq, (void **)&o_rq); iat_hook(e, "ADVAPI32.dll", "RegCloseKey", h_rc, (void **)&o_rc);
    iat_hook(e, "GDI32.dll", "SwapBuffers", h_sb, (void **)&o_sb); iat_hook(e, "WINMM.dll", "timeGetTime", h_tg, (void **)&o_tg); iat_hook(e, "KERNEL32.dll", "CreateFileA", h_cf, (void **)&o_cf);
    { char p[MAX_PATH]; sprintf(p, "%sd3d.on", g_dir); g_d3d = GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; if (g_d3d) iat_hook(e, "DDRAW.dll", "DirectDrawCreateEx", h_ddx, (void **)&o_ddx); }
    CreateThread(0, 0, th, 0, 0, 0);
}
/* 音量はいつも 0 */
typedef void(__stdcall *VOL_t)(void *, int);
void __stdcall h_vol(void *a, int b) { static VOL_t s; HMODULE m = GetModuleHandleA("mss32.dll"); if (!s) s = (VOL_t)GetProcAddress(m, "_AIL_set_digital_master_volume@8"); (void)a; (void)b; }
#endif
