#include "json.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int write_fixture(const wchar_t *path) {
    static const char json[] =
        "["
        "{\"title\":\"Research & Development\",\"category\":\"Files & Storage\",\"cardType\":\"prompt\","
        "\"promptLabel\":\"Port:\",\"promptDefault\":\"443\",\"primaryLabel\":\"Run\","
        "\"secondaryLabel\":\"Open\",\"secondaryCommand\":\"explorer.exe\",\"secondaryArguments\":\"C:\\\\\","
        "\"sound\":\"sounds\\\\click.wav\",\"successSound\":\"sounds\\\\ok.wav\",\"failureSound\":\"sounds\\\\error.wav\"},"
        "{\"title\":\"Already && Escaped\",\"category\":\"Audio && Display\"}"        
        "]";
    FILE *file = NULL;
    if (_wfopen_s(&file, path, L"wb") != 0 || !file) return 0;
    if (fwrite(json, 1, sizeof(json) - 1, file) != sizeof(json) - 1) {
        fclose(file);
        return 0;
    }
    return fclose(file) == 0;
}

static int write_text_fixture(const wchar_t *path, const char *text) {
    FILE *file = NULL;
    size_t length = strlen(text);
    if (_wfopen_s(&file, path, L"wb") != 0 || !file) return 0;
    if (fwrite(text, 1, length, file) != length) {
        fclose(file);
        return 0;
    }
    return fclose(file) == 0;
}

static char *read_file(const wchar_t *path) {
    FILE *file = NULL;
    long length;
    char *text;
    if (_wfopen_s(&file, path, L"rb") != 0 || !file) return NULL;
    if (fseek(file, 0, SEEK_END) != 0 || (length = ftell(file)) < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    text = (char *)calloc((size_t)length + 1, 1);
    if (!text || fread(text, 1, (size_t)length, file) != (size_t)length) {
        free(text);
        fclose(file);
        return NULL;
    }
    fclose(file);
    return text;
}

int main(void) {
    const wchar_t *input_path = L"json_test_input.tmp";
    const wchar_t *output_path = L"json_test_output.tmp";
    const wchar_t *protected_path = L"json_test_protected.tmp";
    const wchar_t *trailing_path = L"json_test_trailing.tmp";
    EntryList entries = {0};
    EntryList reloaded = {0};
    Palette colors = {0};
    Palette reloaded_colors = {0};
    bool needs_save = false;
    char *saved = NULL;
    char *preserved = NULL;
    FILE *protected_file = NULL;
    int passed = 0;
    colors.application_background = RGB(0x1A, 0x1D, 0x23);
    colors.card_background = RGB(0x25, 0x28, 0x30);
    colors.card_hover_background = RGB(0x1E, 0x3A, 0x5F);
    colors.primary_accent = RGB(0x3B, 0x82, 0xF6);
    colors.hover_accent = RGB(0x60, 0xA5, 0xFA);
    colors.admin_badge_background = RGB(0x4A, 0x1F, 0x24);
    colors.admin_badge_text = RGB(0xB9, 0x9A, 0x55);
    colors.admin_badge_border = RGB(0x63, 0x2C, 0x32);
    colors.primary_text = RGB(0xE5, 0xE7, 0xEB);
    colors.muted_text = RGB(0x6B, 0x72, 0x80);
    colors.monospace_text = RGB(0x86, 0xEF, 0xAC);
    colors.interface_border = RGB(0x37, 0x40, 0x4E);
    colors.success_text = RGB(0x4A, 0xDE, 0x80);
    colors.failure_text = RGB(0xF8, 0x71, 0x71);
    colors.graph_primary_line = RGB(0x60, 0xA5, 0xFA);
    colors.graph_secondary_line = RGB(0x86, 0xEF, 0xAC);
    if (!write_fixture(input_path)) goto done;
    if (load_config_from_file(input_path, &entries, &colors, &needs_save) != JSON_LOAD_OK ||
        entries.count != 2 || !needs_save) goto done;
    if (wcscmp(entries.items[0].title, L"Research && Development") != 0 ||
        wcscmp(entries.items[0].category, L"Files && Storage") != 0 ||
        wcscmp(entries.items[0].card_type, L"prompt") != 0 ||
        wcscmp(entries.items[0].prompt_label, L"Port:") != 0 ||
        wcscmp(entries.items[0].prompt_default, L"443") != 0 ||
        wcscmp(entries.items[0].primary_label, L"Run") != 0 ||
        wcscmp(entries.items[0].secondary_label, L"Open") != 0 ||
        wcscmp(entries.items[0].secondary_command, L"explorer.exe") != 0 ||
        wcscmp(entries.items[0].secondary_arguments, L"C:\\") != 0 ||
        wcscmp(entries.items[0].sound, L"sounds\\click.wav") != 0 ||
        wcscmp(entries.items[0].success_sound, L"sounds\\ok.wav") != 0 ||
        wcscmp(entries.items[0].failure_sound, L"sounds\\error.wav") != 0 ||
        wcscmp(entries.items[1].title, L"Already && Escaped") != 0 ||
        wcscmp(entries.items[1].category, L"Audio && Display") != 0 ||
        entries.items[1].card_type[0] != L'\0') goto done;
    if (!save_config_to_file(output_path, &entries, &colors)) goto done;
    saved = read_file(output_path);
    if (!saved || !strstr(saved, "Research & Development") || !strstr(saved, "promptLabel") ||
        !strstr(saved, "secondaryCommand") || !strstr(saved, "successSound") ||
        !strstr(saved, "Already & Escaped") || strstr(saved, "Research && Development") ||
        !strstr(saved, "\"colors\"") || !strstr(saved, "\"cards\"") ||
        !strstr(saved, "\"primaryAccent\": \"#3B82F6\"") ||
        !strstr(saved, "\"successText\": \"#4ADE80\"") ||
        !strstr(saved, "\"failureText\": \"#F87171\"") ||
        !strstr(saved, "\"graphPrimaryLine\": \"#60A5FA\"") ||
        !strstr(saved, "\"graphSecondaryLine\": \"#86EFAC\"")) goto done;
    needs_save = true;
    if (load_config_from_file(output_path, &reloaded, &reloaded_colors, &needs_save) != JSON_LOAD_OK ||
        reloaded.count != 2 || needs_save || reloaded_colors.primary_accent != colors.primary_accent ||
        reloaded_colors.primary_text != colors.primary_text ||
        reloaded_colors.success_text != colors.success_text ||
        reloaded_colors.failure_text != colors.failure_text ||
        reloaded_colors.graph_primary_line != colors.graph_primary_line ||
        reloaded_colors.graph_secondary_line != colors.graph_secondary_line) goto done;
    if (!write_text_fixture(trailing_path, "[{\"title\":\"Invalid suffix\"}] trailing") ||
        load_config_from_file(trailing_path, &reloaded, &reloaded_colors, &needs_save) !=
            JSON_LOAD_PARSE_ERROR) goto done;
    if (_wfopen_s(&protected_file, protected_path, L"wb") != 0 || !protected_file) goto done;
    if (fwrite("preserve", 1, 8, protected_file) != 8) {
        fclose(protected_file);
        protected_file = NULL;
        goto done;
    }
    if (fclose(protected_file) != 0) {
        protected_file = NULL;
        goto done;
    }
    protected_file = NULL;
    if (!SetFileAttributesW(protected_path, FILE_ATTRIBUTE_READONLY)) goto done;
    if (save_config_to_file(protected_path, &entries, &colors)) goto done;
    preserved = read_file(protected_path);
    if (!preserved || strcmp(preserved, "preserve") != 0) goto done;
    passed = 1;

done:
    if (protected_file) fclose(protected_file);
    free(saved);
    free(preserved);
    free_entries(&entries);
    free_entries(&reloaded);
    _wremove(input_path);
    _wremove(output_path);
    _wremove(trailing_path);
    SetFileAttributesW(protected_path, FILE_ATTRIBUTE_NORMAL);
    _wremove(protected_path);
    if (!passed) {
        fputs("JSON parser tests failed\n", stderr);
        return 1;
    }
    puts("JSON parser tests passed");
    return 0;
}
