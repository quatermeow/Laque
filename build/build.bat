@echo off
setlocal enabledelayedexpansion

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
for %%I in ("%SCRIPT_DIR%\..") do set "ROOT=%%~fI"

set "MODE=all"
set "CRT=/MD"
set "WITH_PRESETS=1"
set "OUTDIR=%ROOT%\out"
set "OBJDIR=%TEMP%\laque-build-obj"

:parse
if "%~1"=="" goto done_parse
if /I "%~1"=="lib" (set "MODE=lib" & shift & goto parse)
if /I "%~1"=="static" (set "MODE=lib" & set "CRT=/MT" & shift & goto parse)
if /I "%~1"=="dll" (set "MODE=dll" & shift & goto parse)
if /I "%~1"=="all" (set "MODE=all" & shift & goto parse)
if /I "%~1"=="nopresets" (set "WITH_PRESETS=0" & shift & goto parse)
if /I "%~1"=="--no-presets" (set "WITH_PRESETS=0" & shift & goto parse)
if /I "%~1"=="clean" (
    if exist "%OBJDIR%" rmdir /s /q "%OBJDIR%"
    if exist "%OUTDIR%" rmdir /s /q "%OUTDIR%"
    echo CLEAN_OK
    exit /b 0
)
if /I "%~1"=="--out" (
    set "OUTDIR=%~2"
    shift
    shift
    goto parse
)
shift
goto parse
:done_parse

if not defined VSCMD_VER (
    set "VCVARS="
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%P in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            if exist "%%P\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%P\VC\Auxiliary\Build\vcvars64.bat"
        )
    )
    if "!VCVARS!"=="" (
        for %%R in ("C:\Program Files\Microsoft Visual Studio" "D:\Program Files\Microsoft Visual Studio" "E:\VisualStudio" "C:\VisualStudio" "D:\VisualStudio") do (
            if exist "%%~R\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%~R\VC\Auxiliary\Build\vcvars64.bat"
            for %%Y in (2022 2025 2026 2019) do (
                for %%E in (Community Professional Enterprise BuildTools) do (
                    if exist "%%~R\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%~R\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat"
                )
            )
        )
    )
    if "!VCVARS!"=="" (
        echo ERROR: Could not locate vcvars64.bat. Run from an x64 Native Tools Command Prompt.
        exit /b 2
    )
    set "VSLANG=1033"
    call "!VCVARS!" >nul 2>&1
    if errorlevel 1 (
        echo ERROR: Failed to initialize MSVC environment from !VCVARS!
        exit /b 2
    )
)

if exist "%OBJDIR%" rmdir /s /q "%OBJDIR%"
mkdir "%OBJDIR%" || exit /b 4
if not exist "%OUTDIR%" mkdir "%OUTDIR%" || exit /b 4

set "DIRS=core:src\core layout:src\layout ui:src\ui text:src\text text_dw:src\text\dwrite text_ttf:src\text\ttf plat_null:src\platform\null plat_win:src\platform\win32 ren_root:src\render ren_core:src\render\core ren_null:src\render\null ren_d3d11:src\render\d3d11 ren_d3d12:src\render\d3d12 ren_d3d9:src\render\d3d9 ren_gl:src\render\gl ren_vk:src\render\vulkan"
if "%WITH_PRESETS%"=="1" set "DIRS=%DIRS% presets:src\presets"

set "WINLIBS=d3d11.lib d3d12.lib d3d9.lib opengl32.lib dxgi.lib d3dcompiler.lib dcomp.lib dwrite.lib dwmapi.lib windowscodecs.lib user32.lib gdi32.lib ole32.lib oleaut32.lib oleacc.lib imm32.lib comdlg32.lib shell32.lib"
set "FLAGS=/nologo /std:c++20 /O2 %CRT% /MP /W4 /WX /permissive- /utf-8 /EHsc /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I"%ROOT%\include" /I"%ROOT%\src""

set "COMMON_OBJS="
for %%P in (%DIRS%) do (
    for /f "tokens=1,2 delims=:" %%A in ("%%P") do (
        set "SUBOBJ=%OBJDIR%\obj\%%A"
        if not exist "!SUBOBJ!" mkdir "!SUBOBJ!" || exit /b 4
        set "SRCS="
        for %%F in ("%ROOT%\%%B\*.cpp") do (
            set "SRCS=!SRCS! "%%F""
        )
        if not "!SRCS!"=="" (
            cl %FLAGS% /c /Fo"!SUBOBJ!\\" !SRCS! || exit /b 1
            set "COMMON_OBJS=!COMMON_OBJS! "!SUBOBJ!\*.obj""
        )
    )
)

set "CAPI_SRCS="
if "%WITH_PRESETS%"=="1" (
    for %%F in ("%ROOT%\src\capi\*.cpp") do (
        set "CAPI_SRCS=!CAPI_SRCS! "%%F""
    )
)

if /I "%MODE%"=="lib" call :link_lib || exit /b 1
if /I "%MODE%"=="dll" call :link_dll || exit /b 1
if /I "%MODE%"=="all" (
    call :link_lib || exit /b 1
    call :link_dll || exit /b 1
)

echo BUILD_OK ^(%MODE%^) -^> %OUTDIR%
exit /b 0

:link_lib
set "LIB_OBJS=%COMMON_OBJS%"
if "%WITH_PRESETS%"=="1" (
    set "SUBOBJ=%OBJDIR%\capi_lib"
    if not exist "!SUBOBJ!" mkdir "!SUBOBJ!" || exit /b 4
    cl %FLAGS% /c /Fo"!SUBOBJ!\\" !CAPI_SRCS! || exit /b 1
    set "LIB_OBJS=!LIB_OBJS! "!SUBOBJ!\*.obj""
)
lib /nologo /OUT:"%OUTDIR%\laque.lib" %LIB_OBJS% || exit /b 1
echo LIB_OK -^> %OUTDIR%\laque.lib
exit /b 0

:link_dll
set "DLL_OBJS=%COMMON_OBJS%"
if "%WITH_PRESETS%"=="1" (
    set "SUBOBJ=%OBJDIR%\capi_dll"
    if not exist "!SUBOBJ!" mkdir "!SUBOBJ!" || exit /b 4
    cl %FLAGS% /DLAQUE_BUILD_DLL /c /Fo"!SUBOBJ!\\" !CAPI_SRCS! || exit /b 1
    set "DLL_OBJS=!DLL_OBJS! "!SUBOBJ!\*.obj""
)
link /nologo /DLL /OUT:"%OUTDIR%\laque.dll" /IMPLIB:"%OBJDIR%\laquedll.lib" %DLL_OBJS% %WINLIBS% || exit /b 1
echo DLL_OK -^> %OUTDIR%\laque.dll
exit /b 0
