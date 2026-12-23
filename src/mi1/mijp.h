/* The Secret of Monkey Island: Special Edition 日本語化 DLL 共通ヘッダ */
#pragma once
#include <windows.h>
#include <stdint.h>
#include "sigs.h"

/* ゲーム内の位置は固定値を持たず、復号後の .text をパターン検索して求める（sigs.h） */
extern uint32_t g_addr[S_COUNT];
extern char g_dir[MAX_PATH];      /* ...\\MI1_JP\\ */
extern char g_gamedir[MAX_PATH];

uint8_t *read_file(const char *name, DWORD *n);
int iat_hook(HMODULE mod, const char *dll, const char *fn, void *nf, void **old);
int hook(int sig, void *fn, void **old);

/* EUC-JP の 2 バイト文字の先頭か */
#define JP2(p) ((uint8_t)(p)[0] >= 0xa1 && (uint8_t)(p)[1] >= 0xa1)
int has_jp(const char *s, uint32_t n);

const char *late(const char *s);
void img_init(const char *pakname);
int text_init(void);              /* 文章の差し替え（text.c） */
int draw_init(void);              /* 幅・行分け・描画（draw.c） */

#ifdef MIJP_TEST
void glog(const char *fmt, ...);
void test_init(void);
void test_line(const char *tag, const char *s, int n);
#else
#define glog(...) ((void)0)
#define test_line(...) ((void)0)
#endif
