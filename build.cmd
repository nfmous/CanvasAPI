@echo off
rem Builds the plugins and the script library into dist.
rem Needs Visual Studio's C++ tools, and the VISE SDK headers (vise.h) in .build\sdk or the folder named by VISE_SDK.
setlocal
cd /d "%~dp0"
if not defined VISE_SDK set "VISE_SDK=.build\sdk"
for %%d in (.build dist\plugins dist\scripts\lib) do if not exist %%d mkdir %%d
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS exit /b 1
call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul 2>nul || exit /b 1
set "OPT=/nologo /std:c++17 /O2 /MT /EHsc /W3 /wd4244 /wd4267 /D_CRT_SECURE_NO_WARNINGS /I%VISE_SDK% /Iclient /Isrc"
cl %OPT% /LD src\host.cpp /Fo.build\host.obj /link user32.lib /IMPLIB:.build\host.lib "/OUT:dist\plugins\!!!CanvasAPI.asi" || exit /b 1
cl %OPT% /LD src\menu.cpp /Fo.build\menu.obj /link user32.lib winhttp.lib /IMPLIB:.build\menu.lib "/OUT:dist\plugins\CanvasAPI.asi" || exit /b 1
copy /Y client\canvasapi.luau dist\scripts\lib\ >nul
