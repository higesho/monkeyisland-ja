/* XINPUT1_3.dll の代理: システムの XINPUT1_3.dll（SysWOW64）の全関数を中継する（tools/gen_proxy.py で生成） */
#include <windows.h>

static HMODULE g_real;
void *pf_DllMain;
void *pf_XInputEnable;
void *pf_XInputGetBatteryInformation;
void *pf_XInputGetCapabilities;
void *pf_XInputGetDSoundAudioDeviceGuids;
void *pf_XInputGetKeystroke;
void *pf_XInputGetState;
void *pf_XInputSetState;
void *pf_ord100;
void *pf_ord101;
void *pf_ord102;
void *pf_ord103;

void proxy_init(void)
{
    char path[MAX_PATH];
    UINT n = GetSystemDirectoryA(path, MAX_PATH);
    lstrcpyA(path + n, "\\XINPUT1_3.dll");
    g_real = LoadLibraryA(path);
    if (!g_real) return;
    pf_DllMain = (void *)GetProcAddress(g_real, "DllMain");
    pf_XInputEnable = (void *)GetProcAddress(g_real, "XInputEnable");
    pf_XInputGetBatteryInformation = (void *)GetProcAddress(g_real, "XInputGetBatteryInformation");
    pf_XInputGetCapabilities = (void *)GetProcAddress(g_real, "XInputGetCapabilities");
    pf_XInputGetDSoundAudioDeviceGuids = (void *)GetProcAddress(g_real, "XInputGetDSoundAudioDeviceGuids");
    pf_XInputGetKeystroke = (void *)GetProcAddress(g_real, "XInputGetKeystroke");
    pf_XInputGetState = (void *)GetProcAddress(g_real, "XInputGetState");
    pf_XInputSetState = (void *)GetProcAddress(g_real, "XInputSetState");
    pf_ord100 = (void *)GetProcAddress(g_real, (LPCSTR)100);
    pf_ord101 = (void *)GetProcAddress(g_real, (LPCSTR)101);
    pf_ord102 = (void *)GetProcAddress(g_real, (LPCSTR)102);
    pf_ord103 = (void *)GetProcAddress(g_real, (LPCSTR)103);
}

__declspec(naked) void p_DllMain(void) { __asm { jmp dword ptr [pf_DllMain] } }
__declspec(naked) void p_XInputEnable(void) { __asm { jmp dword ptr [pf_XInputEnable] } }
__declspec(naked) void p_XInputGetBatteryInformation(void) { __asm { jmp dword ptr [pf_XInputGetBatteryInformation] } }
__declspec(naked) void p_XInputGetCapabilities(void) { __asm { jmp dword ptr [pf_XInputGetCapabilities] } }
__declspec(naked) void p_XInputGetDSoundAudioDeviceGuids(void) { __asm { jmp dword ptr [pf_XInputGetDSoundAudioDeviceGuids] } }
__declspec(naked) void p_XInputGetKeystroke(void) { __asm { jmp dword ptr [pf_XInputGetKeystroke] } }
__declspec(naked) void p_XInputGetState(void) { __asm { jmp dword ptr [pf_XInputGetState] } }
__declspec(naked) void p_XInputSetState(void) { __asm { jmp dword ptr [pf_XInputSetState] } }
__declspec(naked) void p_ord100(void) { __asm { jmp dword ptr [pf_ord100] } }
__declspec(naked) void p_ord101(void) { __asm { jmp dword ptr [pf_ord101] } }
__declspec(naked) void p_ord102(void) { __asm { jmp dword ptr [pf_ord102] } }
__declspec(naked) void p_ord103(void) { __asm { jmp dword ptr [pf_ord103] } }
