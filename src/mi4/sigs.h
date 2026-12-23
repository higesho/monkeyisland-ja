/* 検索式フックのパターン（tools/mksig.py が Monkey4.exe の .text から作る。手で直さない）
   pat: 伏せ字付きバイト列、off: 一致位置から目的の位置までの距離
   kind 0: その位置、1: その位置の 4 バイト値（即値のアドレス）、2: その位置の call の行き先 */
#pragma once
typedef struct { const char *name, *pat; int off, kind; } Sig;
enum { S_LOOKUP, S_FETCH, S_CWIDTH, S_BREAK, S_GLYPH, S_PAGE, S_MKPAGE, S_COUNT };
#ifdef EMJP_SIGS_TABLE
static const Sig g_sigs[S_COUNT] = {
    { "LOOKUP", "83 ec 14 53 8b 5c 24 1c 8d 44 24 08 56 85 db 57", 0, 0 },   /* 00420020 */
    { "FETCH", "8b 4c 24 04 8b 01 8a 10 40 88 54 24 04 89 01 8b", 0, 0 },   /* 00433a60 */
    { "CWIDTH", "53 56 8b f1 33 db 57 8b 46 34 85 c0 74 48 8b 56", 0, 0 },   /* 00433d30 */
    { "BREAK", "83 ec 14 53 55 56 8b f1 57 8b 56 3c 8b 46 24 8b", 0, 0 },   /* 00433830 */
    { "GLYPH", "45 c8 8b 51 4c 3b c2 7f 1d 8b 79 68 8b d0 8b 41 48 2b", 2, 0 },   /* 00433373 */
    { "PAGE", "56 8b f1 57 8b 7c 24 10 8b 46 5c 8b 04 b8 85 c0", 0, 0 },   /* 00447570 */
    { "MKPAGE", "6a ff 68 ?? ?? ?? ?? 64 a1 00 00 00 00 50 64 89 25 00 00 00 00 81 ec a8 00 00 00 53", 0, 0 },   /* 004475b0 */
};
#endif
