@echo off
rem Set up the MSVC x86 build environment (Visual Studio 2026 / 18.x, Community or Build Tools, with the C++ x86 toolset).
rem Called by the build scripts when VSCMD_VER is not set yet; finds the install with vswhere instead of a fixed path.
if defined VSCMD_VER (
    if /i "%VSCMD_ARG_TGT_ARCH%"=="x86" exit /b 0
    echo vsenv: this prompt is set up for %VSCMD_ARG_TGT_ARCH%, not x86 - run the build from a plain cmd/PowerShell window 1>&2
    exit /b 1
)
set "HX_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%HX_VSWHERE%" (
    echo vsenv: vswhere.exe not found - install Visual Studio 2026 Community or Build Tools with "Desktop development with C++" 1>&2
    exit /b 1
)
set "HX_VSDIR="
for /f "usebackq delims=" %%i in (`"%HX_VSWHERE%" -latest -products * -version 18.0 -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "HX_VSDIR=%%i"
if not defined HX_VSDIR (
    echo vsenv: no Visual Studio 2026 install with the C++ x86/x64 build tools found 1>&2
    exit /b 1
)
call "%HX_VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>nul
if not defined VSCMD_VER (
    echo vsenv: vcvarsall.bat x86 failed in %HX_VSDIR% 1>&2
    exit /b 1
)
if not exist "%VCToolsInstallDir%atlmfc\include\atlbase.h" (
    echo vsenv: the C++ ATL component is missing - add "C++ ATL for latest build tools (x86 and x64)" in the Visual Studio Installer 1>&2
    exit /b 1
)
exit /b 0
