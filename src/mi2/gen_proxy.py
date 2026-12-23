# src/proxy.c と src/XINPUT1_3.def を作る: システムの XINPUT1_3.dll（32 ビット = SysWOW64）の全関数を中継する
import os, pefile
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'src')
p = pefile.PE(r'C:\Windows\SysWOW64\XInput1_3.dll')
ents = []
for e in p.DIRECTORY_ENTRY_EXPORT.symbols:
    nm = e.name.decode() if e.name else None
    ents.append((nm, e.ordinal))
L = ['/* XINPUT1_3.dll の代理: システムの XINPUT1_3.dll（SysWOW64）の全関数を中継する（tools/gen_proxy.py で生成） */',
     '#include <windows.h>', '', 'static HMODULE g_real;']
names = []
for nm, od in ents:
    sym = nm if nm else 'ord%d' % od
    names.append((sym, nm, od))
    L.append('void *pf_%s;' % sym)
L += ['', 'void proxy_init(void)', '{', '    char path[MAX_PATH];', '    UINT n = GetSystemDirectoryA(path, MAX_PATH);',
      '    lstrcpyA(path + n, "\\\\XINPUT1_3.dll");', '    g_real = LoadLibraryA(path);', '    if (!g_real) return;']
for sym, nm, od in names:
    if nm:
        L.append('    pf_%s = (void *)GetProcAddress(g_real, "%s");' % (sym, nm))
    else:
        L.append('    pf_%s = (void *)GetProcAddress(g_real, (LPCSTR)%d);' % (sym, od))
L += ['}', '']
for sym, nm, od in names:
    L.append('__declspec(naked) void p_%s(void) { __asm { jmp dword ptr [pf_%s] } }' % (sym, sym))
open(os.path.join(SRC, 'proxy.c'), 'w', encoding='utf-8').write('\n'.join(L) + '\n')
D = ['LIBRARY XINPUT1_3', 'EXPORTS']
for sym, nm, od in names:
    if nm:
        D.append('    %s=p_%s @%d' % (nm, sym, od))
    else:
        D.append('    %s=p_%s @%d NONAME' % (sym, sym, od))
open(os.path.join(SRC, 'XINPUT1_3.def'), 'w').write('\n'.join(D) + '\n')
print(len(names), 'functions')
