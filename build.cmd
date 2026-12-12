@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0"
where cl.exe >nul 2>&1
if not errorlevel 1 goto build
set "PROFILE_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%PROFILE_VSWHERE%" goto missing
for /f "usebackq delims=" %%I in (`"%PROFILE_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "PROFILE_VS=%%I"
if not defined PROFILE_VS goto missing
call "%PROFILE_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto missing
:build
if not exist build mkdir build
cl /nologo /W3 /O2 /MT /Iminhook\include /c minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde64.c /Fo:build\
if errorlevel 1 goto failed
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc /LD /Iminhook\include profile_fix.cpp build\buffer.obj build\hook.obj build\trampoline.obj build\hde64.obj /Fe:build\ProfileConfigFix.dll /Fo:build\profile_fix.obj /link advapi32.lib /DYNAMICBASE /NXCOMPAT /INCREMENTAL:NO /IMPLIB:build\ProfileConfigFix.lib
if errorlevel 1 goto failed
if /i not "%~1"=="test" goto done
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc /LD /DPROFILE_FIX_TEST /Iminhook\include profile_fix.cpp build\buffer.obj build\hook.obj build\trampoline.obj build\hde64.obj /Fe:build\ProfileConfigFix-Test.dll /Fo:build\profile_fix_test.obj /link advapi32.lib /DYNAMICBASE /NXCOMPAT /INCREMENTAL:NO /IMPLIB:build\ProfileConfigFix-Test.lib
if errorlevel 1 goto failed
:done
popd
exit /b 0
:missing
echo Run from an MSVC x64 Native Tools prompt, or install Visual Studio C++ Build Tools and a Windows SDK.
:failed
popd
exit /b 1
