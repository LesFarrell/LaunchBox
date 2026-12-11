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

    cl.exe /nologo /W4 /WX /MT /utf-8 entries\entry_order_tests.c entries\entry_order.c entries\entry_category.c entry.c /Fe:entry_order_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\entry_order_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q entry_order_tests.exe entry_order_tests.obj entry_order.obj entry_category.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 entries\entry_category_tests.c entries\entry_category.c entry.c /Fe:entry_category_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\entry_category_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q entry_category_tests.exe entry_category_tests.obj entry_category.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE entries\category_model_tests.c entries\category_model.c entries\entry_category.c entry.c /Fe:category_model_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\category_model_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q category_model_tests.exe category_model_tests.obj category_model.obj entry_category.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE entries\entry_transaction_tests.c entries\entry_transaction.c entries\category_model.c entries\entry_category.c entry.c /Fe:entry_transaction_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\entry_transaction_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q entry_transaction_tests.exe entry_transaction_tests.obj entry_transaction.obj category_model.obj entry_category.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE entries\entry_import_tests.c entries\entry_import.c entries\entry_category.c script_store.c script_io.c batch_convert.c entry.c /Fe:entry_import_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\entry_import_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q entry_import_tests.exe entry_import_tests.obj entry_import.obj entry_category.obj script_store.obj script_io.obj batch_convert.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 runtime\running_tracker_tests.c runtime\running_tracker.c /Fe:running_tracker_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\running_tracker_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q running_tracker_tests.exe running_tracker_tests.obj running_tracker.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 entries\input_template_tests.c entries\input_template.c /Fe:input_template_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\input_template_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q input_template_tests.exe input_template_tests.obj input_template.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 entries\entry_editor_values_tests.c entries\entry_editor_values.c entry.c entry_kind.c /Fe:entry_editor_values_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\entry_editor_values_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q entry_editor_values_tests.exe entry_editor_values_tests.obj entry_editor_values.obj entry.obj entry_kind.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE ui\text_rendering_tests.c ui\text_rendering.c /Fe:text_rendering_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\text_rendering_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q text_rendering_tests.exe text_rendering_tests.obj text_rendering.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE ui\monitor_graph_tests.c ui\monitor_graph.c /Fe:monitor_graph_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\monitor_graph_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q monitor_graph_tests.exe monitor_graph_tests.obj monitor_graph.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE ui\category_combo_tests.c ui\category_combo.c /Fe:category_combo_tests.exe /link comctl32.lib gdi32.lib user32.lib
    if errorlevel 1 exit /b !errorlevel!
    .\category_combo_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q category_combo_tests.exe category_combo_tests.obj category_combo.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE ui\footer_button_tests.c ui\footer_button.c ui\text_rendering.c /Fe:footer_button_tests.exe /link gdi32.lib user32.lib
    if errorlevel 1 exit /b !errorlevel!
    .\footer_button_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q footer_button_tests.exe footer_button_tests.obj footer_button.obj text_rendering.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 ui\card_search_tests.c ui\card_search.c /Fe:card_search_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\card_search_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q card_search_tests.exe card_search_tests.obj card_search.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE ui\card_navigation_tests.c ui\card_navigation.c /Fe:card_navigation_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\card_navigation_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q card_navigation_tests.exe card_navigation_tests.obj card_navigation.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE scripts\pending_script_edit_tests.c scripts\pending_script_edit.c script_io.c /Fe:pending_script_edit_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\pending_script_edit_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q pending_script_edit_tests.exe pending_script_edit_tests.obj pending_script_edit.obj script_io.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE runtime\elevated_script_pipe_tests.c runtime\elevated_script_pipe.c /Fe:elevated_script_pipe_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\elevated_script_pipe_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q elevated_script_pipe_tests.exe elevated_script_pipe_tests.obj elevated_script_pipe.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE runtime\launch_preparation_tests.c runtime\launch_preparation.c script_io.c script_store.c /Fe:launch_preparation_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\launch_preparation_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q launch_preparation_tests.exe launch_preparation_tests.obj launch_preparation.obj script_io.obj script_store.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE runtime\card_sound_tests.c runtime\card_sound.c /Fe:card_sound_tests.exe /link shlwapi.lib winmm.lib
    if errorlevel 1 exit /b !errorlevel!
    .\card_sound_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q card_sound_tests.exe card_sound_tests.obj card_sound.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE runtime\single_instance_tests.c runtime\single_instance.c /Fe:single_instance_tests.exe /link user32.lib
    if errorlevel 1 exit /b !errorlevel!
    .\single_instance_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q single_instance_tests.exe single_instance_tests.obj single_instance.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE config\config_file_io_tests.c config\config_file_io.c /Fe:config_file_io_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\config_file_io_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q config_file_io_tests.exe config_file_io_tests.obj config_file_io.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE config\default_config_tests.c config\default_config.c config\config_file_io.c /Fe:default_config_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\default_config_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q default_config_tests.exe default_config_tests.obj default_config.obj config_file_io.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!

    cl.exe /nologo /W4 /WX /MT /utf-8 /DUNICODE /D_UNICODE config\window_state_tests.c config\window_state.c /Fe:window_state_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\window_state_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q window_state_tests.exe window_state_tests.obj window_state.obj >nul 2>&1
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

    cl.exe /nologo /W4 /WX /MT /utf-8 json_tests.c json.c config\config_file_io.c entry.c /Fe:json_tests.exe
    if errorlevel 1 exit /b !errorlevel!
    .\json_tests.exe
    set "TEST_ERROR=!errorlevel!"
    del /q json_tests.exe json_tests.obj json.obj config_file_io.obj entry.obj >nul 2>&1
    if not "!TEST_ERROR!"=="0" exit /b !TEST_ERROR!
)

cl.exe /nologo /W4 /WX /O1 /GL /Gy /Gw /MT /utf-8 /DUNICODE /D_UNICODE launchbox.c entries\entry_order.c entries\entry_category.c entries\entry_transaction.c entries\category_model.c entries\entry_import.c entries\input_template.c entries\entry_editor_values.c runtime\running_tracker.c runtime\elevated_script_pipe.c runtime\launch_preparation.c runtime\card_sound.c runtime\entry_launcher.c runtime\process_control.c runtime\single_instance.c scripts\pending_script_edit.c ui\icon_cache.c ui\text_rendering.c ui\monitor_graph.c ui\category_combo.c ui\footer_button.c ui\card_search.c ui\card_navigation.c ui\modal_message_loop.c ui\context_menu.c ui\text_prompt_dialog.c ui\message_dialog.c ui\entry_editor_dialog.c config\config_file_io.c config\default_config.c config\window_state.c batch_convert.c layout.c live_card_runtime.c web_status_runtime.c monitor_state.c process_runtime.c entry.c entry_kind.c process_match.c path_utils.c web_client.c palette.c script_io.c script_store.c json.c feed_parser.c launchbox_res.res /Fe:!LAUNCHBOX_OUTPUT! /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS
set "BUILD_ERROR=!errorlevel!"
del /q launchbox.obj entry_order.obj entry_category.obj entry_transaction.obj category_model.obj entry_import.obj input_template.obj entry_editor_values.obj running_tracker.obj elevated_script_pipe.obj launch_preparation.obj card_sound.obj entry_launcher.obj process_control.obj single_instance.obj pending_script_edit.obj icon_cache.obj text_rendering.obj monitor_graph.obj category_combo.obj footer_button.obj card_search.obj card_navigation.obj modal_message_loop.obj context_menu.obj text_prompt_dialog.obj message_dialog.obj entry_editor_dialog.obj config_file_io.obj default_config.obj window_state.obj batch_convert.obj layout.obj live_card_runtime.obj web_status_runtime.obj monitor_state.obj process_runtime.obj entry.obj entry_kind.obj process_match.obj path_utils.obj web_client.obj palette.obj script_io.obj script_store.obj json.obj feed_parser.obj launchbox_res.res >nul 2>&1
if not "!BUILD_ERROR!"=="0" exit /b !BUILD_ERROR!

echo Built !LAUNCHBOX_OUTPUT!
