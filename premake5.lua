local root_dir = path.getabsolute(".")

workspace "Launcher"
    location "build/premake"
    configurations { "Debug", "Release" }
    platforms { "x64" }
    architecture "x86_64"
    startproject "launchbox"

    language "C"
    cdialect "C11"
    characterset "Unicode"
    staticruntime "On"
    runtime "Release"
    warnings "Extra"
    fatalwarnings "All"
    flags { "MultiProcessorCompile" }
    defines { "UNICODE", "_UNICODE" }
    includedirs { root_dir }

    filter "action:vs*"
        buildoptions { "/utf-8" }
        systemversion "latest"

    filter "configurations:Debug"
        symbols "On"
        optimize "Off"

    filter "configurations:Release"
        symbols "Off"
        optimize "Size"
        linktimeoptimization "On"

    filter {}

local application_sources = {
    "launchbox.c",
    "entries/entry_order.c",
    "entries/entry_category.c",
    "entries/entry_transaction.c",
    "entries/category_model.c",
    "entries/entry_import.c",
    "entries/input_template.c",
    "entries/entry_editor_values.c",
    "runtime/running_tracker.c",
    "runtime/elevated_script_pipe.c",
    "runtime/launch_preparation.c",
    "runtime/card_sound.c",
    "runtime/entry_launcher.c",
    "runtime/process_control.c",
    "runtime/single_instance.c",
    "scripts/pending_script_edit.c",
    "ui/icon_cache.c",
    "ui/text_rendering.c",
    "ui/monitor_graph.c",
    "ui/category_combo.c",
    "ui/footer_button.c",
    "ui/card_search.c",
    "ui/card_navigation.c",
    "ui/modal_message_loop.c",
    "ui/context_menu.c",
    "ui/text_prompt_dialog.c",
    "ui/message_dialog.c",
    "ui/entry_editor_dialog.c",
    "config/config_file_io.c",
    "config/default_config.c",
    "config/window_state.c",
    "batch_convert.c",
    "layout.c",
    "live_card_runtime.c",
    "web_status_runtime.c",
    "monitor_state.c",
    "process_runtime.c",
    "entry.c",
    "entry_kind.c",
    "process_match.c",
    "path_utils.c",
    "web_client.c",
    "palette.c",
    "script_io.c",
    "script_store.c",
    "json.c",
    "feed_parser.c"
}

project "launchbox"
    kind "WindowedApp"
    targetname "launchbox"
    targetdir (root_dir)
    objdir "build/obj/%{cfg.buildcfg}/%{prj.name}"
    files (application_sources)
    files { "**.h", "launchbox.rc", "resource.h", "assets/launchbox.ico" }
    links {
        "advapi32",
        "comctl32",
        "comdlg32",
        "gdi32",
        "iphlpapi",
        "msimg32",
        "ole32",
        "pdh",
        "psapi",
        "shell32",
        "shlwapi",
        "user32",
        "winhttp",
        "winmm",
        "wlanapi",
        "ws2_32"
    }

local function unit_test(name, sources)
    project(name)
        kind "ConsoleApp"
        targetdir "build/tests/%{cfg.buildcfg}"
        objdir "build/obj/%{cfg.buildcfg}/%{prj.name}"
        files(sources)
end

group "Tests"

unit_test("entry_tests", {
    "entry_tests.c", "entry.c"
})

unit_test("entry_kind_tests", {
    "entry_kind_tests.c", "entry_kind.c"
})

unit_test("entry_order_tests", {
    "entries/entry_order_tests.c", "entries/entry_order.c",
    "entries/entry_category.c", "entry.c"
})

unit_test("entry_category_tests", {
    "entries/entry_category_tests.c", "entries/entry_category.c", "entry.c"
})

unit_test("entry_transaction_tests", {
    "entries/entry_transaction_tests.c", "entries/entry_transaction.c",
    "entries/category_model.c", "entries/entry_category.c", "entry.c"
})

unit_test("category_model_tests", {
    "entries/category_model_tests.c", "entries/category_model.c",
    "entries/entry_category.c", "entry.c"
})

unit_test("entry_import_tests", {
    "entries/entry_import_tests.c", "entries/entry_import.c",
    "entries/entry_category.c", "script_store.c", "script_io.c",
    "batch_convert.c", "entry.c"
})

unit_test("running_tracker_tests", {
    "runtime/running_tracker_tests.c", "runtime/running_tracker.c"
})

unit_test("input_template_tests", {
    "entries/input_template_tests.c", "entries/input_template.c"
})

unit_test("entry_editor_values_tests", {
    "entries/entry_editor_values_tests.c", "entries/entry_editor_values.c",
    "entry.c", "entry_kind.c"
})

unit_test("text_rendering_tests", {
    "ui/text_rendering_tests.c", "ui/text_rendering.c"
})

unit_test("monitor_graph_tests", {
    "ui/monitor_graph_tests.c", "ui/monitor_graph.c"
})

unit_test("category_combo_tests", {
    "ui/category_combo_tests.c", "ui/category_combo.c"
})

project "category_combo_tests"
    links { "comctl32", "gdi32", "user32" }

unit_test("footer_button_tests", {
    "ui/footer_button_tests.c", "ui/footer_button.c", "ui/text_rendering.c"
})

project "footer_button_tests"
    links { "gdi32", "user32" }

unit_test("card_search_tests", {
    "ui/card_search_tests.c", "ui/card_search.c"
})

unit_test("card_navigation_tests", {
    "ui/card_navigation_tests.c", "ui/card_navigation.c"
})

unit_test("pending_script_edit_tests", {
    "scripts/pending_script_edit_tests.c", "scripts/pending_script_edit.c", "script_io.c"
})

unit_test("elevated_script_pipe_tests", {
    "runtime/elevated_script_pipe_tests.c", "runtime/elevated_script_pipe.c"
})

unit_test("launch_preparation_tests", {
    "runtime/launch_preparation_tests.c", "runtime/launch_preparation.c",
    "script_io.c", "script_store.c"
})

unit_test("card_sound_tests", {
    "runtime/card_sound_tests.c", "runtime/card_sound.c"
})

project "card_sound_tests"
    links { "shlwapi", "winmm" }

unit_test("single_instance_tests", {
    "runtime/single_instance_tests.c", "runtime/single_instance.c"
})

project "single_instance_tests"
    links { "user32" }

unit_test("config_file_io_tests", {
    "config/config_file_io_tests.c", "config/config_file_io.c"
})

unit_test("default_config_tests", {
    "config/default_config_tests.c", "config/default_config.c",
    "config/config_file_io.c"
})

unit_test("window_state_tests", {
    "config/window_state_tests.c", "config/window_state.c"
})

unit_test("batch_convert_tests", {
    "batch_convert_tests.c", "batch_convert.c"
})

unit_test("layout_tests", {
    "layout_tests.c", "layout.c"
})

unit_test("live_card_runtime_tests", {
    "live_card_runtime_tests.c", "live_card_runtime.c", "entry_kind.c"
})

unit_test("process_match_tests", {
    "process_match_tests.c", "process_match.c"
})

unit_test("process_runtime_tests", {
    "process_runtime_tests.c", "process_runtime.c", "process_match.c", "entry_kind.c"
})

unit_test("path_utils_tests", {
    "path_utils_tests.c", "path_utils.c"
})

unit_test("web_client_tests", {
    "web_client_tests.c", "web_client.c", "feed_parser.c"
})

unit_test("web_status_runtime_tests", {
    "web_status_runtime_tests.c", "web_status_runtime.c", "web_client.c", "feed_parser.c"
})

unit_test("script_io_tests", {
    "script_io_tests.c", "script_io.c"
})

unit_test("feed_parser_tests", {
    "feed_parser_tests.c", "feed_parser.c"
})

unit_test("json_tests", {
    "json_tests.c", "json.c", "config/config_file_io.c", "entry.c"
})
