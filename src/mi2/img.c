/* 文字の焼き込まれた画像：ゲームが画像を展開した直後に、日本語版との差分（MI2_JP\img.bin）を XOR で当てる。
 * 画像は「12 バイトの頭 + gzip」。gzip の末尾にある展開後の CRC32 と大きさで見分け、合わないものには当てない。 */
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "mijp.h"

typedef struct { uint32_t crc, len, n; const uint8_t *d; } Img;
static Img *g_img; static int g_nimg; static const uint8_t *g_end;
static void *o_unz;

static int load(void)
{
    DWORD fn; uint8_t *f = read_file("img.bin", &fn), *q; uint32_t n, i, k;
    if (!f || fn < 8 || memcmp(f, "MIM2", 4)) { free(f); return 0; }
    n = *(uint32_t *)(f + 4); q = f + 8; g_end = f + fn;
    if (n > 4096 || !(g_img = (Img *)calloc(n, sizeof(Img)))) { free(f); return 0; }
    for (i = 0; i < n && q + 12 <= g_end; i++) {
        Img *m = &g_img[i]; m->crc = *(uint32_t *)q; m->len = *(uint32_t *)(q + 4); m->n = *(uint32_t *)(q + 8); q += 12; m->d = q;
        for (k = 0; k < m->n; k++) {
            uint32_t o, l; if (g_end - q < 8) return 0; o = *(uint32_t *)q; l = *(uint32_t *)(q + 4); q += 8;
            if (l > (uint32_t)(g_end - q) || o > m->len || l > m->len - o) return 0; q += l;
        }
        g_nimg = i + 1;
    }
    return g_nimg > 0;
}
/* o: +0x20 読んだ大きさ, +0x24 読んだ中身, +0x28 展開後の大きさ, +0x2c 展開先 */
static const Img *which(uint8_t *o)
{
    uint8_t *f = *(uint8_t **)(o + 0x24); uint32_t n = *(uint32_t *)(o + 0x20), c, l; int i;
    if (!f || n < 32 || f[12] != 0x1f || f[13] != 0x8b) return 0;
    c = *(uint32_t *)(f + n - 8); l = *(uint32_t *)(f + n - 4);
    for (i = 0; i < g_nimg; i++) if (g_img[i].crc == c && g_img[i].len == l) return &g_img[i];
    return 0;
}
static void __cdecl apply(uint8_t *o)
{
    const Img *m = which(o); uint8_t *b; const uint8_t *q; uint32_t k, i;
    if (!m) return;
    b = *(uint8_t **)(o + 0x2c); if (!b || *(uint32_t *)(o + 0x28) < m->len) return;
    for (q = m->d, k = 0; k < m->n; k++) { uint32_t p = *(uint32_t *)q, l = *(uint32_t *)(q + 4); q += 8; for (i = 0; i < l; i++) b[p + i] ^= q[i]; q += l; }
    glog("img %08x", m->crc);
}
static __declspec(naked) void h_unz(void)       /* 展開が終わり「済み」の印を立てる直前。edi=読み込み中の画像 */
{
    __asm {
        pushad
        push edi
        call apply
        add esp, 4
        popad
        jmp o_unz
    }
}
int img_init(void) { return !load() || hook(S_UNZ, h_unz, &o_unz); }
