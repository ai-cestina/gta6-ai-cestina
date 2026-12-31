@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1 || exit /b 1
if not exist build mkdir build
python tools\check_texts.py || exit /b 1
python tools\build_bin.py || exit /b 1
python tools\check_bin.py build\cs_ui.bin || exit /b 1
set "F=/nologo /std:c++20 /O2 /W4 /WX /EHsc /MT /utf-8 /DNDEBUG /Fobuild\"
rem GAME_SITES: folder with the real game_sites.h. Without it src\game_sites.example.h is used.
if defined GAME_SITES set F=%F% /I"%GAME_SITES%"
rem UPDATE_URL: folder with the published cs_ui.version and cs_ui.bin, unless cs_hook.ini says otherwise.
rem Empty: the module does not use the network.
if defined UPDATE_URL set F=%F% /DCS_HOOK_UPDATE_URL=\"%UPDATE_URL%\"
rem The version shown in the properties of the DLL.
python tools\version_h.py || exit /b 1
rc /nologo /i src /fo build\cs_hook.res src\cs_hook.rc || exit /b 1
cl %F% /LD src\cs_hook.cpp build\cs_hook.res /Febuild\cs_hook.dll /link /DYNAMICBASE /NXCOMPAT /DELAYLOAD:winhttp.dll /DELAYLOAD:bcrypt.dll /DELAYLOAD:shell32.dll /DELAYLOAD:ole32.dll || exit /b 1
rem The installer holds the two files made above.
rc /nologo /i src /fo build\setup.res src\setup.rc || exit /b 1
cl %F% src\setup.cpp build\setup.res /Febuild\setup.exe /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /MANIFEST:NO /DEPENDENTLOADFLAG:0x800 || exit /b 1
