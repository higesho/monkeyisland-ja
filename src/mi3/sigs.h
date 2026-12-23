/* 検索式フックのパターン（tools/mksig.py が scummvm.exe の .text から作る。手で直さない）
   pat: 伏せ字付きバイト列、off: 一致位置から目的の位置までの距離
   kind 0: その位置、1: その位置の 4 バイト値（即値のアドレス）、2: その位置の call の行き先 */
#pragma once
typedef struct { const char *name, *pat; int off, kind; } Sig;
enum { S_CJK, S_XLAT, S_CONV, S_VERB, S_WIDTH, S_BREAK, S_PRINT, S_NW, S_NH, S_NDRAW, S_SCHAR, S_SSTR, S_SWRAP, S_STRIP, S_GUI, S_COUNT };
#ifdef CMJP_SIGS_TABLE
static const Sig g_sigs[S_COUNT] = {
    { "CJK", "55 89 e5 57 56 53 89 cb 8d 4d c0 83 ec 7c e8 ?? ?? ?? ?? 0f", 0, 0 },   /* 0048d604 */
    { "XLAT", "55 89 e5 57 56 53 89 cb 83 ec 5c 8b 45 0c 8b ?? ?? ?? ?? 00", 0, 0 },   /* 00424d04 */
    { "CONV", "55 89 e5 57 56 53 89 ce ?? ?? ?? ?? 00 00 8b 5d 0c 8b 7d 08", 0, 0 },   /* 004244b0 */
    { "VERB", "55 89 e5 57 56 53 81 ec 4c 03 00 00 8b 45 08 85", 0, 0 },   /* 00429abc */
    { "WIDTH", "?? ?? ?? ?? 00 00 89 e5 57 56 53 83 ec 3c 8b 41", 0, 0 },   /* 0048c180 */
    { "BREAK", "?? ?? ?? ?? 00 00 89 e5 57 56 53 89 cf 83 ec 2c 8b 41 2c ??", 0, 0 },   /* 0048c3f0 */
    { "PRINT", "55 89 e5 57 56 53 89 cb 83 ec 6c ?? ?? ?? ?? 8b 75 0c 75 1c", 0, 0 },   /* 0048b8a0 */
    { "NW", "55 89 e5 83 ec 18 0f b6 45 08 83 f8 7f 7e 1c 8b", 0, 0 },   /* 004ed432 */
    { "NH", "55 89 e5 83 ec 18 0f b6 45 08 83 f8 7f 7e 14 8b", 0, 0 },   /* 004ed484 */
    { "NDRAW", "55 89 e5 57 56 53 89 ce 83 ec 7c 8b 49 04 8b 5d", 0, 0 },   /* 004ed7ee */
    { "SCHAR", "55 89 e5 57 56 53 89 cf 83 ec 3c 0f b6 75 18 ??", 0, 0 },   /* 00449128 */
    { "SSTR", "55 89 e5 57 56 53 8d 9d e8 fe ff ff ?? ?? ?? ?? 00 00 8b 45", 0, 0 },   /* 0044951e */
    { "SWRAP", "55 89 e5 57 56 53 81 ec 2c 03 00 00 8b 45 28 8b", 0, 0 },   /* 00449632 */
    { "STRIP", "55 89 e5 57 56 53 83 ec 2c 8b 41 04 8b 55 20 8b", 0, 0 },   /* 0049d004 */
    { "GUI", "55 89 e5 57 56 53 89 ce 83 ec 5c 80 7d 28 00 8b", 0, 0 },   /* 011b80a4 */
};
#endif
