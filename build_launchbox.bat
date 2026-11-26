@echo off
setlocal EnableExtensions EnableDelayedExpansion

where cl.exe >nul 2>&1
if errorlevel 1 (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "!VSWHERE!" (
        echo Error: MSVC was not found. Install Visual Studio with the Desktop development with C++ workload. 1>&2
        exit /b 1
    )

    for /f "usebackq tokens=*" %%I in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%I"
    if not defined VSINSTALL (
        echo Error: No Visual Studio installation with the MSVC toolchain was found. 1>&2
        exit /b 1
    )

    call "!VSINSTALL!\VC\Auxiliary\Build\vcvars64.bat" >nul
    if errorlevel 1 exit /b 1
)

rc.exe /nologo /fo launchbox_res.res launchbox.rc
if errorlevel 1 exit /b %errorlevel%

cl.exe /nologo /O1 /GL /Gy /Gw /MT /utf-8 /DUNICODE /D_UNICODE launchbox.c json.c dialogs.c launchbox_res.res /Fe:launchbox.exe /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS
set "BUILD_ERROR=!errorlevel!"
del /q launchbox.obj json.obj dialogs.obj launchbox_res.res >nul 2>&1
if not "!BUILD_ERROR!"=="0" exit /b !BUILD_ERROR!

echo Built launchbox.exe
