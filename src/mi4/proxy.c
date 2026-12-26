/* dinput.dll の代理: システムの dinput.dll（SysWOW64）の全関数を中継する（tools/gen_proxy.py で生成） */
#include <windows.h>

static HMODULE g_real;
void *pf_DirectInputCreateA;
void *pf_DirectInputCreateEx;
void *pf_DirectInputCreateW;
void *pf_DllCanUnloadNow;
void *pf_DllGetClassObject;
void *pf_DllRegisterServer;
void *pf_DllUnregisterServer;

void proxy_init(void)
{
    char path[MAX_PATH];
    UINT n = GetSystemDirectoryA(path, MAX_PATH);
    lstrcpyA(path + n, "\\dinput.dll");
    g_real = LoadLibraryA(path);
    if (!g_real) return;
    pf_DirectInputCreateA = (void *)GetProcAddress(g_real, "DirectInputCreateA");
    pf_DirectInputCreateEx = (void *)GetProcAddress(g_real, "DirectInputCreateEx");
    pf_DirectInputCreateW = (void *)GetProcAddress(g_real, "DirectInputCreateW");
    pf_DllCanUnloadNow = (void *)GetProcAddress(g_real, "DllCanUnloadNow");
    pf_DllGetClassObject = (void *)GetProcAddress(g_real, "DllGetClassObject");
    pf_DllRegisterServer = (void *)GetProcAddress(g_real, "DllRegisterServer");
    pf_DllUnregisterServer = (void *)GetProcAddress(g_real, "DllUnregisterServer");
}

__declspec(naked) void p_DirectInputCreateA(void) { __asm { jmp dword ptr [pf_DirectInputCreateA] } }
__declspec(naked) void p_DirectInputCreateEx(void) { __asm { jmp dword ptr [pf_DirectInputCreateEx] } }
__declspec(naked) void p_DirectInputCreateW(void) { __asm { jmp dword ptr [pf_DirectInputCreateW] } }
__declspec(naked) void p_DllCanUnloadNow(void) { __asm { jmp dword ptr [pf_DllCanUnloadNow] } }
__declspec(naked) void p_DllGetClassObject(void) { __asm { jmp dword ptr [pf_DllGetClassObject] } }
__declspec(naked) void p_DllRegisterServer(void) { __asm { jmp dword ptr [pf_DllRegisterServer] } }
__declspec(naked) void p_DllUnregisterServer(void) { __asm { jmp dword ptr [pf_DllUnregisterServer] } }
