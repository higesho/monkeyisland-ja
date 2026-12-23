@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
set O=..\build\release
set OUT=..\build\XINPUT1_3.dll
set DEF=
if "%1"=="test" (
  set O=..\build\test
  set OUT=..\build\test\XINPUT1_3.dll
  set DEF=/DMIJP_TEST
)
if not exist ..\build mkdir ..\build
if not exist %O% mkdir %O%
set MH=minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde32.c
if exist mijp.rc (rc /nologo /fo %O%\mijp.res mijp.rc || exit /b 1) else (echo. > nul)
set RES=
if exist %O%\mijp.res set RES=%O%\mijp.res
cl /nologo /O2 /arch:IA32 /MT /W3 /utf-8 /LD /D_CRT_SECURE_NO_WARNINGS %DEF% /Fo%O%\ proxy.c mijp.c text.c draw.c img.c test.c %MH% %RES% /Fe%OUT% /link /DEF:XINPUT1_3.def kernel32.lib user32.lib gdi32.lib dxguid.lib user32.lib advapi32.lib || exit /b 1
