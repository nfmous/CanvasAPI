@echo off
rem build.cmd        the public build, into dist
rem build.cmd dev    the development build, into .build\dev, and the tests' programs
rem build.cmd test   both
setlocal
cd /d "%~dp0"
if not defined VISE_SDK set "VISE_SDK=.build\sdk"
for %%d in (.build dist\plugins dist\scripts\lib .build\dev\plugins .build\dev\scripts\lib) do if not exist %%d mkdir %%d
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS exit /b 1
call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul 2>nul || exit /b 1
set "OPT=/nologo /std:c++17 /O2 /MT /EHsc /W3 /wd4244 /wd4267 /D_CRT_SECURE_NO_WARNINGS /I%VISE_SDK% /Iclient /Isrc"
if /i "%1"=="layout" goto layout
if /i "%1"=="dev" goto dev
call :plugins dist "" || exit /b 1
if /i not "%1"=="test" exit /b 0
:dev
call :plugins .build\dev /DCANVASAPI_DEV || exit /b 1
cl %OPT% /LD demo\demo.cpp /Fo.build\demo.obj /link /IMPLIB:.build\demo.lib /OUT:.build\Demo.asi || exit /b 1
cl %OPT% /LD demo\simple.cpp /Fo.build\simple.obj /link /IMPLIB:.build\simple.lib /OUT:.build\Simple.asi || exit /b 1
cl %OPT% /LD test\plain_hud.cpp /Fo.build\plain.obj /link /IMPLIB:.build\plain.lib /OUT:.build\PlainHud.asi || exit /b 1
cl %OPT% /LD test\parts.cpp /Fo.build\parts.obj /link user32.lib /IMPLIB:.build\parts.lib /OUT:.build\vise_core.dll || exit /b 1
cl %OPT% test\run.cpp /Fo.build\run.obj /Fe.build\test.exe || exit /b 1
:layout
cl %OPT% test\layout_test.cpp /Fo.build\layout_test.obj /Fe.build\layout_test.exe || exit /b 1
.build\layout_test.exe || exit /b 1
cl %OPT% /Itest test\ui_test.cpp /Fo.build\ui_test.obj /Fe.build\ui_test.exe || exit /b 1
.build\ui_test.exe
exit /b

:plugins
cl %OPT% %~2 /LD src\host.cpp /Fo.build\host.obj /link user32.lib /IMPLIB:.build\host.lib "/OUT:%~1\plugins\!!!CanvasAPI.asi" || exit /b 1
cl %OPT% %~2 /LD src\menu.cpp /Fo.build\menu.obj /link user32.lib /IMPLIB:.build\menu.lib "/OUT:%~1\plugins\CanvasAPI.asi" || exit /b 1
copy /Y client\canvasapi.luau "%~1\scripts\lib\" >nul
exit /b
