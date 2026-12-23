/* 検索式フックのパターン（tools/mksig.py が 復号後の Monkey2.exe の .text から作る。手で直さない）
   pat: 伏せ字付きバイト列、off: 一致位置から目的の位置までの距離
   kind 0: その位置、1: その位置の 4 バイト値（即値のアドレス）、2: その位置の call の行き先 */
#pragma once
typedef struct { const char *name, *pat; int off, kind; } Sig;
enum { S_LOADUI, S_LOADSP, S_WIDTH, S_DRAW, S_WRAP, S_PUSHLINE, S_QUAD, S_UNZ, S_DEV, S_COUNT };
#ifdef MIJP_SIGS_TABLE
static const Sig g_sigs[S_COUNT] = {
    { "LOADUI", "81 ec 04 01 00 00 53 8b 9c 24 10 01 00 00 56 8b", 0, 0 },   /* 00482610 */
    { "LOADSP", "81 ec 04 01 00 00 53 55 56 8b f1 8b 4e 08 8b 06", 0, 0 },   /* 004826f0 */
    { "WIDTH", "83 ec 24 0f 57 d2 f3 0f 10 5f 10 53 55 8b 6c 24", 0, 0 },   /* 004dc880 */
    { "DRAW", "55 8b ec 83 e4 f8 83 ec 2c 53 8b 5d 08 33 c0 56", 0, 0 },   /* 004dbfa0 */
    { "WRAP", "83 ec 4c 0f 57 c0 f3 0f 11 44 24 40 33 c9 89 4c", 0, 0 },   /* 004dd390 */
    { "PUSHLINE", "83 ec 08 56 8b f0 8b 46 04 39 46 10 75 28 8d 0c 00 89 4c 24 08 83 f9 01 c7 44 24 04 01 00 00 00 8d 4c 24 04 72 04 8d 4c 24 08 8b 09 3b c8 76 06 51 e8 ?? ?? ?? ?? 8b 46 10 3b 46 04 73 2b 8b 0e", 0, 0 },   /* 004dd970 */
    { "QUAD", "55 8b ec 83 e4 f8 83 ec 10 f3 0f 10 45 24 d9 45", 0, 0 },   /* 004dac60 */
    { "UNZ", "6a 01 83 c7 0c 57 ff 15 ?? ?? ?? ?? 5f 5e 5b 8b", 0, 0 },   /* 004d5371 */
    { "DEV", "8b 0d ?? ?? ?? ?? 8b 11 50 0f b6 c3 6a 06 50 51 8b 8a", 2, 1 },   /* 004d9f60 */
};
#endif
