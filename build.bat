@echo off
setlocal
set "PROJ=%~dp0"
if "%PROJ:~-1%"=="\" set "PROJ=%PROJ:~0,-1%"
set "BUILD=%PROJ%\build"
set "OUT=%PROJ%\dist"
if not exist "%BUILD%" mkdir "%BUILD%"
if not exist "%OUT%" mkdir "%OUT%"

set "VCVARS32="
for %%P in (
    "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat"
    "C:\Program Files\Microsoft Visual Studio\18\Professional\VC\Auxiliary\Build\vcvars32.bat"
    "C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Auxiliary\Build\vcvars32.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars32.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars32.bat"
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
) do (
    if exist %%P set "VCVARS32=%%~P"
)

if "%VCVARS32%"=="" (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "%VSWHERE%" (
        for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            if exist "%%I\VC\Auxiliary\Build\vcvars32.bat" set "VCVARS32=%%I\VC\Auxiliary\Build\vcvars32.bat"
        )
    )
)

if "%VCVARS32%"=="" (
    echo [ERROR] Could not locate Visual Studio vcvars32.bat
    exit /b 1
)

call "%VCVARS32%" >nul

if not exist "%PROJ%\third_party\md4c\src\md4c.c" (
    echo [ERROR] Missing third_party\md4c submodule.
    echo         Run: git submodule update --init --recursive
    exit /b 1
)

echo [1/3] Compiling resources (XP-compatible manifest + DIB icon)...
rc /nologo /fo "%BUILD%\resource.res" "%PROJ%\src\resource.rc"
if errorlevel 1 exit /b 1

echo [2/3] Compiling C sources (IA-32, Zero-CRT, Windows XP 5.01)...
cl /nologo /c /O2 /Oi /GS- /arch:IA32 /W3 /utf-8 /DUNICODE /D_UNICODE /DMD4C_USE_UTF8 /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0501 /DWINVER=0x0501 ^
    /I "%PROJ%\src" /I "%PROJ%\third_party\md4c\src" /Fo"%BUILD%\\" ^
    "%PROJ%\third_party\md4c\src\md4c.c" ^
    "%PROJ%\third_party\md4c\src\entity.c" ^
    "%PROJ%\src\xp_crt.c" ^
    "%PROJ%\src\i18n.c" ^
    "%PROJ%\src\config.c" ^
    "%PROJ%\src\syntax.c" ^
    "%PROJ%\src\md_doc.c" ^
    "%PROJ%\src\theme.c" ^
    "%PROJ%\src\anno.c" ^
    "%PROJ%\src\math_render.c" ^
    "%PROJ%\src\diagram\diagram.c" ^
    "%PROJ%\src\diagram\diagram_render.c" ^
    "%PROJ%\src\diagram\algorithms\layered.c" ^
    "%PROJ%\src\diagram\types\flowchart.c" ^
    "%PROJ%\src\diagram\types\sequence.c" ^
    "%PROJ%\src\diagram\types\class_diagram.c" ^
    "%PROJ%\src\diagram\types\state_diagram.c" ^
    "%PROJ%\src\diagram\types\er_diagram.c" ^
    "%PROJ%\src\diagram\types\pie.c" ^
    "%PROJ%\src\diagram\types\gantt.c" ^
    "%PROJ%\src\diagram\types\timeline.c" ^
    "%PROJ%\src\diagram\types\mindmap.c" ^
    "%PROJ%\src\diagram\types\xy_chart.c" ^
    "%PROJ%\src\svg_render.c" ^
    "%PROJ%\src\viewer.c" ^
    "%PROJ%\src\print.c" ^
    "%PROJ%\src\layout.c" ^
    "%PROJ%\src\render.c" ^
    "%PROJ%\src\main.c"
if errorlevel 1 exit /b 1

echo [3/3] Linking ShinkouMDReader.exe (Subsystem 5.01, Zero-CRT)...
link /nologo /NODEFAULTLIB /MANIFEST:NO /SUBSYSTEM:WINDOWS,5.01 /OSVERSION:5.01 /ENTRY:WinMainCRTStartup /OPT:REF /OPT:ICF /RELEASE ^
    /OUT:"%OUT%\ShinkouMDReader.exe" ^
    "%BUILD%\md4c.obj" ^
    "%BUILD%\entity.obj" ^
    "%BUILD%\xp_crt.obj" ^
    "%BUILD%\i18n.obj" ^
    "%BUILD%\config.obj" ^
    "%BUILD%\syntax.obj" ^
    "%BUILD%\md_doc.obj" ^
    "%BUILD%\theme.obj" ^
    "%BUILD%\anno.obj" ^
    "%BUILD%\math_render.obj" ^
    "%BUILD%\diagram.obj" ^
    "%BUILD%\diagram_render.obj" ^
    "%BUILD%\layered.obj" ^
    "%BUILD%\flowchart.obj" ^
    "%BUILD%\sequence.obj" ^
    "%BUILD%\class_diagram.obj" ^
    "%BUILD%\state_diagram.obj" ^
    "%BUILD%\er_diagram.obj" ^
    "%BUILD%\pie.obj" ^
    "%BUILD%\gantt.obj" ^
    "%BUILD%\timeline.obj" ^
    "%BUILD%\mindmap.obj" ^
    "%BUILD%\xy_chart.obj" ^
    "%BUILD%\svg_render.obj" ^
    "%BUILD%\viewer.obj" ^
    "%BUILD%\print.obj" ^
    "%BUILD%\layout.obj" ^
    "%BUILD%\render.obj" ^
    "%BUILD%\main.obj" ^
    "%BUILD%\resource.res" ^
    kernel32.lib user32.lib gdi32.lib comdlg32.lib shell32.lib
if errorlevel 1 exit /b 1

echo [OK] Built "%OUT%\ShinkouMDReader.exe"
dir "%OUT%\ShinkouMDReader.exe"
endlocal
