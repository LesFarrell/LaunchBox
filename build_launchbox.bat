@echo off
setlocal EnableExtensions EnableDelayedExpansion

set "LAUNCHBOX_OUTPUT=launchbox.exe"
if not "%~2"=="" set "LAUNCHBOX_OUTPUT=%~2"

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

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE batch_convert_tests.c batch_convert.c /Fe:batch_convert_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\batch_convert_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q batch_convert_tests.exe batch_convert_tests.obj batch_convert.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE layout_tests.c layout.c /Fe:layout_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\layout_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q layout_tests.exe layout_tests.obj layout.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE live_card_runtime_tests.c live_card_runtime.c entry_kind.c /Fe:live_card_runtime_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\live_card_runtime_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q live_card_runtime_tests.exe live_card_runtime_tests.obj live_card_runtime.obj entry_kind.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE process_match_tests.c process_match.c /Fe:process_match_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\process_match_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q process_match_tests.exe process_match_tests.obj process_match.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE process_runtime_tests.c process_runtime.c process_match.c entry_kind.c /Fe:process_runtime_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\process_runtime_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q process_runtime_tests.exe process_runtime_tests.obj process_runtime.obj process_match.obj entry_kind.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE path_utils_tests.c path_utils.c /Fe:path_utils_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\path_utils_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q path_utils_tests.exe path_utils_tests.obj path_utils.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE web_client_tests.c web_client.c feed_parser.c /Fe:web_client_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\web_client_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q web_client_tests.exe web_client_tests.obj web_client.obj feed_parser.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE web_status_runtime_tests.c web_status_runtime.c web_client.c feed_parser.c /Fe:web_status_runtime_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\web_status_runtime_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q web_status_runtime_tests.exe web_status_runtime_tests.obj web_status_runtime.obj web_client.obj feed_parser.obj >nul 2>&1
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

cl.exe /nologo /W4 /WX /O1 /GL /Gy /Gw /MT /utf-8 /DUNICODE /D_UNICODE launchbox.c batch_convert.c layout.c live_card_runtime.c web_status_runtime.c monitor_state.c process_runtime.c entry.c entry_kind.c process_match.c path_utils.c web_client.c palette.c script_io.c json.c dialogs.c feed_parser.c launchbox_res.res /Fe:!LAUNCHBOX_OUTPUT! /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS
set "BUILD_ERROR=!errorlevel!"
del /q launchbox.obj batch_convert.obj layout.obj live_card_runtime.obj web_status_runtime.obj monitor_state.obj process_runtime.obj entry.obj entry_kind.obj process_match.obj path_utils.obj web_client.obj palette.obj script_io.obj json.obj dialogs.obj feed_parser.obj launchbox_res.res >nul 2>&1
if not "!BUILD_ERROR!"=="0" exit /b !BUILD_ERROR!

echo Built !LAUNCHBOX_OUTPUT!
