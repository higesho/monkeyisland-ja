/* 文字の焼き込まれた画像：pak を読んだ直後に、日本語版との差分（MI1_JP\img.bin）を XOR で当てる。
 * 差分は画像ごとの相対位置で持ち、pak の目次から実際の位置を求める。大きさが違えば当てない。 */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "mijp.h"

typedef struct { uint32_t off, len; const uint8_t *d; } Run;
static Run *g_run; static int g_nrun;
static HANDLE volatile g_h[64];      /* 開いている pak（資源ごとに開き直される） */
static char g_pakname[32];
typedef HANDLE(WINAPI *CF_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); static CF_t o_cf;
typedef BOOL(WINAPI *RF_t)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED); static RF_t o_rf;
typedef BOOL(WINAPI *CH_t)(HANDLE); static CH_t o_ch;

static int cmp(const void *a, const void *b) { uint32_t x = ((Run *)a)->off, y = ((Run *)b)->off; return x < y ? -1 : x > y; }

static int rd(HANDLE h, uint32_t off, void *p, uint32_t n)
{
    DWORD k = 0;
    return SetFilePointer(h, off, 0, FILE_BEGIN) == off && ReadFile(h, p, n, &k, 0) && k == n;
}

/* 目次と差分を突き合わせて、pak の絶対位置に直した表を作る */
static int load(const char *pak)
{
    HANDLE h; uint32_t hd[10], n, i, j, ne; uint8_t *f = 0, *q, *end, *ent = 0; char *nam = 0; DWORD fn; int cap = 0, imgs = 0;
    f = read_file("img.bin", &fn); if (!f || fn < 12 || memcmp(f, "MIMG", 4)) { free(f); return 0; }
    h = CreateFileA(pak, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) { free(f); return 0; }
    if (!rd(h, 0, hd, 40) || memcmp(hd, "KAPL", 4) || hd[7] > 0x1000000 || hd[8] > 0x1000000) goto done;
    ent = (uint8_t *)malloc(hd[7]); nam = (char *)malloc(hd[8] + 1); if (!ent || !nam) goto done;
    if (!rd(h, hd[3], ent, hd[7]) || !rd(h, hd[4], nam, hd[8])) goto done;
    nam[hd[8]] = 0; ne = hd[7] / 20; n = *(uint32_t *)(f + 4); q = f + 12; end = f + fn;
    for (i = 0; i < n && q + 2 <= end; i++) {
        uint32_t ln = *(uint16_t *)q, size, nr, base = 0; const char *nm = (char *)q + 2; q += 2 + ln; if (q + 12 > end) break;
        size = *(uint32_t *)q; nr = *(uint32_t *)(q + 8); q += 12;
        const char *w = nam;                         /* 名前の位置欄は当てにならないので並び順に読む */
        for (j = 0; j < ne && w < nam + hd[8]; j++) {
            uint32_t *e = (uint32_t *)(ent + j * 20), wl = (uint32_t)strlen(w);
            if (wl == ln && e[2] == size && !e[4] && !memcmp(w, nm, ln)) { base = hd[5] + e[0]; break; }
            w += wl + 1;
        }
        if (!base) glog("img: not found %.*s", (int)ln, nm); else imgs++;
        while (nr-- && q + 8 <= end) {
            uint32_t o = *(uint32_t *)q, l = *(uint32_t *)(q + 4); q += 8; if (l > (uint32_t)(end - q)) { q = end; break; }
            if (base) {
                if (g_nrun == cap) { Run *t = (Run *)realloc(g_run, (cap = cap ? cap * 2 : 4096) * sizeof(Run)); if (!t) goto done; g_run = t; }
                g_run[g_nrun].off = base + o; g_run[g_nrun].len = l; g_run[g_nrun++].d = q;
            }
            q += l;
        }
    }
    qsort(g_run, g_nrun, sizeof(Run), cmp); glog("img: %d images, %d runs", imgs, g_nrun);
done:
    CloseHandle(h); free(ent); free(nam);
    if (!g_nrun) free(f);
    return g_nrun > 0;
}

static void apply(uint8_t *b, uint32_t pos, uint32_t n)
{
    int lo = 0, hi = g_nrun, m; uint32_t k;
    while (lo < hi) { m = (lo + hi) / 2; if (g_run[m].off + g_run[m].len <= pos) lo = m + 1; else hi = m; }
    for (; lo < g_nrun && g_run[lo].off < pos + n; lo++) {
        Run *r = &g_run[lo]; uint32_t s = r->off > pos ? r->off : pos, e = r->off + r->len; if (e > pos + n) e = pos + n;
        for (k = s; k < e; k++) b[k - pos] ^= r->d[k - r->off];
    }
}

static int slot(HANDLE h) { int i; for (i = 0; i < 64; i++) if (g_h[i] == h) return i; return -1; }

static HANDLE WINAPI h_cf(LPCSTR name, DWORD acc, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t)
{
    HANDLE h = o_cf(name, acc, sh, sa, disp, fl, t); int n = name ? (int)strlen(name) : 0, k = (int)strlen(g_pakname);
    if (h != INVALID_HANDLE_VALUE && n >= k && !_stricmp(name + n - k, g_pakname)) {
        static int tried; if (!tried) { tried = 1; load(name); }
        for (n = 0; n < 64; n++) if (!InterlockedCompareExchangePointer((PVOID volatile *)&g_h[n], h, 0)) break;
    }
    return h;
}

static BOOL WINAPI h_rf(HANDLE h, LPVOID b, DWORD n, LPDWORD got, LPOVERLAPPED ov)
{
    uint32_t pos; BOOL r; DWORD k = 0, er;
    if (!g_nrun || !h || slot(h) < 0) return o_rf(h, b, n, got, ov);
    pos = ov ? ov->Offset : SetFilePointer(h, 0, 0, FILE_CURRENT);
    r = o_rf(h, b, n, got ? got : &k, ov); er = GetLastError();
    if (!r && ov && er == ERROR_IO_PENDING) {       /* 非同期なら終わりまで待ってから当てる */
        if (GetOverlappedResult(h, ov, got ? got : &k, TRUE)) apply((uint8_t *)b, pos, got ? *got : k);
        SetLastError(er); return r;
    }
    if (r) apply((uint8_t *)b, pos, got ? *got : k);
    SetLastError(er); return r;
}
static BOOL WINAPI h_ch(HANDLE h) { int i = h ? slot(h) : -1; if (i >= 0) g_h[i] = 0; return o_ch(h); }

void img_init(const char *pakname)
{
    HMODULE exe = GetModuleHandleA(0); strncpy(g_pakname, pakname, sizeof g_pakname - 1);
    if (!iat_hook(exe, "kernel32.dll", "ReadFile", h_rf, (void **)&o_rf)) return;
    iat_hook(exe, "kernel32.dll", "CloseHandle", h_ch, (void **)&o_ch);
    iat_hook(exe, "kernel32.dll", "CreateFileA", h_cf, (void **)&o_cf);
}
