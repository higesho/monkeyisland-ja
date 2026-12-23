#pragma once
#include <windows.h>
#include <stdint.h>
#include "sigs.h"
extern char g_dir[MAX_PATH], g_exedir[MAX_PATH];
extern uint32_t g_addr[S_COUNT];
#ifdef CMJP_TEST
void glog(const char *fmt, ...);
void test_init(void);
void test_rec(const char *tag, const char *s);
#else
#define glog(...) ((void)0)
#endif
uint8_t *read_file(const char *name, DWORD *n);
int hook(int sig, void *fn, void **old);
int iat_hook(HMODULE mod, const char *dll, const char *fn, void *nf, void **old);
int text_init(void);
int draw_init(void);
void gui_init(void);
int to_euc(const char *t, char *o, int cap, const char *who);
void menu_text(uint8_t *px, int pitch, int W, int H, int bpp, int x, int y, int w, int fh, const uint8_t *s, uint32_t color, int align);
/* 文字は EUC-JP の 2 バイト。0xA9・0xAA 区は、元の字形にしかない字（™ や é など）の入れ物にする */
#define JP2(p) ((uint8_t)(p)[0] >= 0xa1 && (uint8_t)(p)[0] != 0xff && (uint8_t)(p)[1] >= 0xa1 && (uint8_t)(p)[1] != 0xff)
#define RAWCODE(a) ((uint8_t)(a) == 0xa9 || (uint8_t)(a) == 0xaa)
int code_norm(const uint8_t *s, uint8_t *d, int cap);
