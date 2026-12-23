/* 検索式フックのパターン（tools/mksig.py が 復号後の MISE.exe の .text から作る。手で直さない）
   pat: 伏せ字付きバイト列、off: 一致位置から目的の位置までの距離
   kind 0: その位置、1: その位置の 4 バイト値（即値のアドレス）、2: その位置の call の行き先 */
#pragma once
typedef struct { const char *name, *pat; int off, kind; } Sig;
enum { S_LOADTXT, S_LEV, S_WIDTH, S_DRAW, S_WRAP, S_PUSHLINE, S_QUAD, S_DEV, S_COUNT };
#ifdef MIJP_SIGS_TABLE
static const Sig g_sigs[S_COUNT] = {
    { "LOADTXT", "55 8b ec 83 e4 f8 83 ec 1c 53 56 33 c0 8b f1 33", 0, 0 },   /* 00456d80 */
    { "LEV", "8b 44 24 04 83 ec 0c 53 8b 5c 24 18 55 57 8d 50", 0, 0 },   /* 004574b0 */
    { "WIDTH", "83 ec 2c 53 55 8b 6c 24 38 56 57 8b 7c 24 48 33", 0, 0 },   /* 004863c0 */
    { "DRAW", "83 ec 34 53 8b 5c 24 3c 55 33 ed 39 6c 24 44 56", 0, 0 },   /* 00485900 */
    { "WRAP", "83 ec 48 0f 57 c0 f3 0f 11 44 24 40 33 c9 89 4c", 0, 0 },   /* 00486730 */
    { "PUSHLINE", "83 ec 08 56 8b f0 8b 46 04 39 46 10 75 28 8d 0c 00 89 4c 24 08 83 f9 01 c7 44 24 04 01 00 00 00 8d 4c 24 04 72 04 8d 4c 24 08 8b 09 3b c8 76 06 51 e8 ?? ?? ?? ?? 8b 46 10 3b 46 04 73 2c 8b 0e", 0, 0 },   /* 00486d90 */
    { "QUAD", "53 8b 5c 24 08 8b 43 08 8d 48 01 3b 4b 04 56 57", 0, 0 },   /* 00484200 */
    { "DEV", "a1 ?? ?? ?? ?? 85 c0 8b 4f 24 74 2c 33 d2 2b ca 74", 1, 1 },   /* 004835e1 */
};
#endif
