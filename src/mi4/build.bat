@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
set O=..\build\release
set OUT=..\build\dinput.dll
set DEF=
if "%1"=="test" (
  set O=..\build\test
  set OUT=..\build\test\dinput.dll
  set DEF=/DEMJP_TEST
)
if not exist ..\build mkdir ..\build
if not exist %O% mkdir %O%
set MH=minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde32.c
if exist emjp.rc (rc /nologo /fo %O%\emjp.res emjp.rc || exit /b 1) else (echo. > nul)
set RES=
if exist %O%\emjp.res set RES=%O%\emjp.res
cl /nologo /O2 /arch:IA32 /MT /W3 /utf-8 /LD /D_CRT_SECURE_NO_WARNINGS %DEF% /Fo%O%\ proxy.c emjp.c text.c draw.c movie.c test.c %MH% %RES% /Fe%OUT% /link /DEF:dinput.def kernel32.lib user32.lib || exit /b 1
