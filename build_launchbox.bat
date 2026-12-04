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

if /i "%~1"=="test" (
    cl.exe /nologo /W4 /WX /MT /utf-8 entry_tests.c entry.c /Fe:entry_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\entry_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q entry_tests.exe entry_tests.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 entry_kind_tests.c entry_kind.c /Fe:entry_kind_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\entry_kind_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q entry_kind_tests.exe entry_kind_tests.obj entry_kind.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 script_io_tests.c script_io.c /Fe:script_io_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\script_io_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q script_io_tests.exe script_io_tests.obj script_io.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 feed_parser_tests.c feed_parser.c /Fe:feed_parser_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\feed_parser_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q feed_parser_tests.exe feed_parser_tests.obj feed_parser.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 json_tests.c json.c entry.c /Fe:json_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\json_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q json_tests.exe json_tests.obj json.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!
)

cl.exe /nologo /W4 /WX /O1 /GL /Gy /Gw /MT /utf-8 /DUNICODE /D_UNICODE launchbox.c entry.c entry_kind.c palette.c script_io.c json.c dialogs.c feed_parser.c launchbox_res.res /Fe:launchbox.exe /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS
set "BUILD_ERROR=!errorlevel!"
del /q launchbox.obj entry.obj entry_kind.obj palette.obj script_io.obj json.obj dialogs.obj feed_parser.obj launchbox_res.res >nul 2>&1
if not "!BUILD_ERROR!"=="0" exit /b !BUILD_ERROR!

echo Built launchbox.exe
