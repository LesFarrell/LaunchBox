#include "json.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct {
    const char *cur;
} JsonParser;

static wchar_t *wcsdup_local(const wchar_t *src) {
    if (!src) return NULL;
    size_t len = wcslen(src);
    wchar_t *copy = (wchar_t *)calloc(len + 1, sizeof(wchar_t));
    if (!copy) return NULL;
    memcpy(copy, src, (len + 1) * sizeof(wchar_t));
    return copy;
}

static char *strdup_local(const char *src, size_t len) {
    char *copy = (char *)calloc(len + 1, 1);
    if (!copy) return NULL;
    memcpy(copy, src, len);
    copy[len] = '\0';
    return copy;
}

static wchar_t *utf8_to_wide_dup(const char *src) {
    if (!src) return NULL;
    int needed = MultiByteToWideChar(CP_UTF8, 0, src, -1, NULL, 0);
    if (needed <= 0) return wcsdup_local(L"");
    wchar_t *dst = (wchar_t *)calloc((size_t)needed, sizeof(wchar_t));
    if (!dst) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, needed);
    return dst;
}

void free_entry(Entry *entry) {
    int i;
    free(entry->category);
    free(entry->title);
    free(entry->description);
    free(entry->command);
    free(entry->arguments);
    free(entry->working_directory);
    for (i = 0; i < entry->script_count; ++i) {
        free(entry->script_lines[i]);
    }
    free(entry->script_lines);
    free(entry->script_file);
    free(entry->rss_url);
    free(entry->card_type);
    free(entry->prompt_label);
    free(entry->prompt_default);
    free(entry->primary_label);
    free(entry->secondary_label);
    free(entry->secondary_command);
    free(entry->secondary_arguments);
    free(entry->sound);
    free(entry->success_sound);
    free(entry->failure_sound);
    memset(entry, 0, sizeof(*entry));
}

void free_entries(EntryList *list) {
    int i;
    for (i = 0; i < list->count; ++i) {
        free_entry(&list->items[i]);
    }
    free(list->items);
    memset(list, 0, sizeof(*list));
}

static bool append_entry(EntryList *list, const Entry *entry) {
    if (list->count == list->capacity) {
        int new_capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        Entry *items = (Entry *)realloc(list->items, (size_t)new_capacity * sizeof(Entry));
        if (!items) return false;
        list->items = items;
        list->capacity = new_capacity;
    }
    list->items[list->count] = *entry;
    list->count++;
    return true;
}

static void skip_ws(JsonParser *p) {
    while (*p->cur == ' ' || *p->cur == '\t' || *p->cur == '\r' || *p->cur == '\n') {
        p->cur++;
    }
}

static bool consume_char(JsonParser *p, char c) {
    skip_ws(p);
    if (*p->cur != c) return false;
    p->cur++;
    return true;
}

static bool parse_literal(JsonParser *p, const char *lit) {
    size_t len;
    skip_ws(p);
    len = strlen(lit);
    if (strncmp(p->cur, lit, len) != 0) return false;
    p->cur += len;
    return true;
}

static bool append_utf8_char(char **buf, size_t *len, size_t *cap, unsigned codepoint) {
    unsigned char tmp[4];
    int count = 0;
    if (codepoint <= 0x7F) {
        tmp[count++] = (unsigned char)codepoint;
    } else if (codepoint <= 0x7FF) {
        tmp[count++] = (unsigned char)(0xC0 | ((codepoint >> 6) & 0x1F));
        tmp[count++] = (unsigned char)(0x80 | (codepoint & 0x3F));
    } else if (codepoint <= 0xFFFF) {
        tmp[count++] = (unsigned char)(0xE0 | ((codepoint >> 12) & 0x0F));
        tmp[count++] = (unsigned char)(0x80 | ((codepoint >> 6) & 0x3F));
        tmp[count++] = (unsigned char)(0x80 | (codepoint & 0x3F));
    } else {
        tmp[count++] = (unsigned char)(0xF0 | ((codepoint >> 18) & 0x07));
        tmp[count++] = (unsigned char)(0x80 | ((codepoint >> 12) & 0x3F));
        tmp[count++] = (unsigned char)(0x80 | ((codepoint >> 6) & 0x3F));
        tmp[count++] = (unsigned char)(0x80 | (codepoint & 0x3F));
    }
    if (*len + (size_t)count + 1 > *cap) {
        size_t new_cap = (*cap == 0) ? 32 : (*cap * 2);
        while (*len + (size_t)count + 1 > new_cap) new_cap *= 2;
        char *new_buf = (char *)realloc(*buf, new_cap);
        if (!new_buf) return false;
        *buf = new_buf;
        *cap = new_cap;
    }
    memcpy(*buf + *len, tmp, (size_t)count);
    *len += (size_t)count;
    (*buf)[*len] = '\0';
    return true;
}

static bool parse_hex4(const char *s, unsigned *out) {
    unsigned value = 0;
    int i;
    for (i = 0; i < 4; ++i) {
        char c = s[i];
        value <<= 4;
        if (c >= '0' && c <= '9') value |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') value |= (unsigned)(10 + c - 'a');
        else if (c >= 'A' && c <= 'F') value |= (unsigned)(10 + c - 'A');
        else return false;
    }
    *out = value;
    return true;
}

static bool append_raw_byte(char **buf, size_t *len, size_t *cap, unsigned char byte) {
    if (*len + 2 > *cap) {
        size_t new_cap = (*cap == 0) ? 32 : (*cap * 2);
        char *new_buf = (char *)realloc(*buf, new_cap);
        if (!new_buf) return false;
        *buf = new_buf;
        *cap = new_cap;
    }
    (*buf)[(*len)++] = (char)byte;
    (*buf)[*len] = '\0';
    return true;
}

static char *parse_json_string_utf8(JsonParser *p) {
    char *buf = NULL;
    size_t len = 0, cap = 0;
    skip_ws(p);
    if (*p->cur != '"') return NULL;
    p->cur++;
    while (*p->cur && *p->cur != '"') {
        unsigned char ch = (unsigned char)*p->cur++;
        if (ch == '\\') {
            char esc = *p->cur++;
            unsigned escaped;
            switch (esc) {
                case '"': escaped = '"'; break;
                case '\\': escaped = '\\'; break;
                case '/': escaped = '/'; break;
                case 'b': escaped = '\b'; break;
                case 'f': escaped = '\f'; break;
                case 'n': escaped = '\n'; break;
                case 'r': escaped = '\r'; break;
                case 't': escaped = '\t'; break;
                case 'u': {
                    unsigned cp = 0;
                    if (!parse_hex4(p->cur, &cp)) {
                        free(buf);
                        return NULL;
                    }
                    p->cur += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && p->cur[0] == '\\' && p->cur[1] == 'u') {
                        unsigned low = 0;
                        if (parse_hex4(p->cur + 2, &low) && low >= 0xDC00 && low <= 0xDFFF) {
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                            p->cur += 6;
                        }
                    }
                    if (!append_utf8_char(&buf, &len, &cap, cp)) {
                        free(buf);
                        return NULL;
                    }
                    continue;
                }
                default:
                    free(buf);
                    return NULL;
            }
            if (!append_utf8_char(&buf, &len, &cap, escaped)) {
                free(buf);
                return NULL;
            }
            continue;
        }
        if (!append_raw_byte(&buf, &len, &cap, ch)) {
            free(buf);
            return NULL;
        }
    }
    if (*p->cur != '"') {
        free(buf);
        return NULL;
    }
    p->cur++;
    if (!buf) buf = strdup_local("", 0);
    return buf;
}

static wchar_t *parse_json_string_w(JsonParser *p) {
    char *utf8 = parse_json_string_utf8(p);
    wchar_t *wide;
    if (!utf8) return NULL;
    wide = utf8_to_wide_dup(utf8);
    free(utf8);
    return wide;
}

static bool escape_drawtext_ampersands(wchar_t **value) {
    const wchar_t *src;
    wchar_t *escaped;
    size_t length;
    size_t extra = 0;
    size_t read;
    size_t written = 0;
    if (!value || !*value) return false;
    src = *value;
    length = wcslen(src);
    for (read = 0; read < length; ++read) {
        if (src[read] != L'&') continue;
        if (read + 1 < length && src[read + 1] == L'&') read++;
        else extra++;
    }
    if (extra == 0) return true;
    escaped = (wchar_t *)calloc(length + extra + 1, sizeof(wchar_t));
    if (!escaped) return false;
    for (read = 0; read < length; ++read) {
        escaped[written++] = src[read];
        if (src[read] == L'&') {
            if (read + 1 < length && src[read + 1] == L'&') escaped[written++] = src[++read];
            else escaped[written++] = L'&';
        }
    }
    escaped[written] = L'\0';
    free(*value);
    *value = escaped;
    return true;
}

static bool skip_json_value(JsonParser *p);

static bool skip_json_array(JsonParser *p) {
    if (!consume_char(p, '[')) return false;
    skip_ws(p);
    if (consume_char(p, ']')) return true;
    while (true) {
        if (!skip_json_value(p)) return false;
        skip_ws(p);
        if (consume_char(p, ']')) return true;
        if (!consume_char(p, ',')) return false;
    }
}

static bool skip_json_object(JsonParser *p) {
    if (!consume_char(p, '{')) return false;
    skip_ws(p);
    if (consume_char(p, '}')) return true;
    while (true) {
        char *key = parse_json_string_utf8(p);
        if (!key) return false;
        free(key);
        if (!consume_char(p, ':')) return false;
        if (!skip_json_value(p)) return false;
        skip_ws(p);
        if (consume_char(p, '}')) return true;
        if (!consume_char(p, ',')) return false;
    }
}

static bool skip_json_value(JsonParser *p) {
    skip_ws(p);
    if (*p->cur == '"') {
        char *s = parse_json_string_utf8(p);
        free(s);
        return s != NULL;
    }
    if (*p->cur == '{') return skip_json_object(p);
    if (*p->cur == '[') return skip_json_array(p);
    if (parse_literal(p, "true")) return true;
    if (parse_literal(p, "false")) return true;
    if (parse_literal(p, "null")) return true;
    if (*p->cur == '-' || (*p->cur >= '0' && *p->cur <= '9')) {
        char *end;
        strtod(p->cur, &end);
        if (end == p->cur) return false;
        p->cur = end;
        return true;
    }
    return false;
}

static bool parse_string_array(JsonParser *p, wchar_t ***out_lines, int *out_count) {
    wchar_t **lines = NULL;
    int count = 0;
    int cap = 0;
    if (!consume_char(p, '[')) return false;
    skip_ws(p);
    if (consume_char(p, ']')) {
        *out_lines = NULL;
        *out_count = 0;
        return true;
    }
    while (true) {
        wchar_t *line = parse_json_string_w(p);
        if (!line) goto fail;
        if (count == cap) {
            int new_cap = cap == 0 ? 4 : cap * 2;
            wchar_t **new_lines = (wchar_t **)realloc(lines, (size_t)new_cap * sizeof(wchar_t *));
            if (!new_lines) {
                free(line);
                goto fail;
            }
            lines = new_lines;
            cap = new_cap;
        }
        lines[count++] = line;
        skip_ws(p);
        if (consume_char(p, ']')) break;
        if (!consume_char(p, ',')) goto fail;
    }
    *out_lines = lines;
    *out_count = count;
    return true;

fail:
    while (count > 0) free(lines[--count]);
    free(lines);
    return false;
}

static bool parse_bool_value(JsonParser *p, bool *out) {
    if (parse_literal(p, "true")) {
        *out = true;
        return true;
    }
    if (parse_literal(p, "false")) {
        *out = false;
        return true;
    }
    return false;
}

static bool parse_int_value(JsonParser *p, int *out) {
    char *end;
    long value;
    skip_ws(p);
    if (*p->cur != '-' && (*p->cur < '0' || *p->cur > '9')) return false;
    value = strtol(p->cur, &end, 10);
    if (end == p->cur) return false;
    p->cur = end;
    *out = (int)value;
    return true;
}

static bool parse_entry_object(JsonParser *p, Entry *entry) {
    memset(entry, 0, sizeof(*entry));
    entry->keep_open = true;
    entry->sort_order = -1;
    if (!consume_char(p, '{')) return false;
    skip_ws(p);
    if (consume_char(p, '}')) return true;
    while (true) {
        char *key = parse_json_string_utf8(p);
        bool ok = false;
        if (!key) return false;
        if (!consume_char(p, ':')) {
            free(key);
            return false;
        }
        if (strcmp(key, "category") == 0) {
            entry->category = parse_json_string_w(p);
            ok = entry->category != NULL;
        } else if (strcmp(key, "title") == 0) {
            entry->title = parse_json_string_w(p);
            ok = entry->title != NULL;
        } else if (strcmp(key, "description") == 0) {
            entry->description = parse_json_string_w(p);
            ok = entry->description != NULL;
        } else if (strcmp(key, "command") == 0) {
            entry->command = parse_json_string_w(p);
            ok = entry->command != NULL;
        } else if (strcmp(key, "arguments") == 0 || strcmp(key, "args") == 0) {
            wchar_t *value = parse_json_string_w(p);
            if (value) {
                if (entry->arguments) free(entry->arguments);
                entry->arguments = value;
                ok = true;
            }
        } else if (strcmp(key, "workingDirectory") == 0) {
            entry->working_directory = parse_json_string_w(p);
            ok = entry->working_directory != NULL;
        } else if (strcmp(key, "script") == 0) {
            ok = parse_string_array(p, &entry->script_lines, &entry->script_count);
        } else if (strcmp(key, "scriptFile") == 0) {
            entry->script_file = parse_json_string_w(p);
            ok = entry->script_file != NULL;
        } else if (strcmp(key, "rssUrl") == 0) {
            entry->rss_url = parse_json_string_w(p);
            ok = entry->rss_url != NULL;
        } else if (strcmp(key, "cardType") == 0) {
            entry->card_type = parse_json_string_w(p);
            ok = entry->card_type != NULL;
        } else if (strcmp(key, "promptLabel") == 0) {
            entry->prompt_label = parse_json_string_w(p);
            ok = entry->prompt_label != NULL;
        } else if (strcmp(key, "promptDefault") == 0) {
            entry->prompt_default = parse_json_string_w(p);
            ok = entry->prompt_default != NULL;
        } else if (strcmp(key, "primaryLabel") == 0) {
            entry->primary_label = parse_json_string_w(p);
            ok = entry->primary_label != NULL;
        } else if (strcmp(key, "secondaryLabel") == 0) {
            entry->secondary_label = parse_json_string_w(p);
            ok = entry->secondary_label != NULL;
        } else if (strcmp(key, "secondaryCommand") == 0) {
            entry->secondary_command = parse_json_string_w(p);
            ok = entry->secondary_command != NULL;
        } else if (strcmp(key, "secondaryArguments") == 0) {
            entry->secondary_arguments = parse_json_string_w(p);
            ok = entry->secondary_arguments != NULL;
        } else if (strcmp(key, "sound") == 0) {
            entry->sound = parse_json_string_w(p);
            ok = entry->sound != NULL;
        } else if (strcmp(key, "successSound") == 0) {
            entry->success_sound = parse_json_string_w(p);
            ok = entry->success_sound != NULL;
        } else if (strcmp(key, "failureSound") == 0) {
            entry->failure_sound = parse_json_string_w(p);
            ok = entry->failure_sound != NULL;
        } else if (strcmp(key, "runHidden") == 0) {
            ok = parse_bool_value(p, &entry->run_hidden);
        } else if (strcmp(key, "keepOpen") == 0) {
            ok = parse_bool_value(p, &entry->keep_open);
        } else if (strcmp(key, "admin") == 0 || strcmp(key, "elevated") == 0 ||
                   strcmp(key, "requiresAdmin") == 0) {
            ok = parse_bool_value(p, &entry->elevated);
        } else if (strcmp(key, "sortOrder") == 0) {
            ok = parse_int_value(p, &entry->sort_order);
        } else if (strcmp(key, "confirmBeforeLaunch") == 0) {
            ok = parse_bool_value(p, &entry->confirm_before_launch);
        } else {
            ok = skip_json_value(p);
        }
        free(key);
        if (!ok) return false;
        skip_ws(p);
        if (consume_char(p, '}')) break;
        if (!consume_char(p, ',')) return false;
    }
    if (!entry->category) entry->category = wcsdup_local(L"");
    if (!entry->title) entry->title = wcsdup_local(L"");
    if (!entry->description) entry->description = wcsdup_local(L"");
    if (!entry->command) entry->command = wcsdup_local(L"");
    if (!entry->arguments) entry->arguments = wcsdup_local(L"");
    if (!entry->working_directory) entry->working_directory = wcsdup_local(L"");
    if (!entry->script_file) entry->script_file = wcsdup_local(L"");
    if (!entry->rss_url) entry->rss_url = wcsdup_local(L"");
    if (!entry->card_type) entry->card_type = wcsdup_local(L"");
    if (!entry->prompt_label) entry->prompt_label = wcsdup_local(L"");
    if (!entry->prompt_default) entry->prompt_default = wcsdup_local(L"");
    if (!entry->primary_label) entry->primary_label = wcsdup_local(L"");
    if (!entry->secondary_label) entry->secondary_label = wcsdup_local(L"");
    if (!entry->secondary_command) entry->secondary_command = wcsdup_local(L"");
    if (!entry->secondary_arguments) entry->secondary_arguments = wcsdup_local(L"");
    if (!entry->sound) entry->sound = wcsdup_local(L"");
    if (!entry->success_sound) entry->success_sound = wcsdup_local(L"");
    if (!entry->failure_sound) entry->failure_sound = wcsdup_local(L"");
    if (!(entry->category && entry->title && entry->description && entry->command && entry->arguments &&
          entry->working_directory && entry->script_file && entry->rss_url && entry->card_type &&
          entry->prompt_label && entry->prompt_default && entry->primary_label && entry->secondary_label &&
          entry->secondary_command && entry->secondary_arguments && entry->sound &&
          entry->success_sound && entry->failure_sound)) return false;
    return escape_drawtext_ampersands(&entry->category) &&
           escape_drawtext_ampersands(&entry->title);
}

static bool parse_entries_json(const char *json, EntryList *list) {
    JsonParser p;
    p.cur = json;
    if (!consume_char(&p, '[')) return false;
    skip_ws(&p);
    if (consume_char(&p, ']')) return true;
    while (true) {
        Entry entry;
        if (!parse_entry_object(&p, &entry)) {
            free_entry(&entry);
            return false;
        }
        if (!append_entry(list, &entry)) {
            free_entry(&entry);
            return false;
        }
        skip_ws(&p);
        if (consume_char(&p, ']')) break;
        if (!consume_char(&p, ',')) return false;
    }
    return true;
}

static bool read_file_utf8(const wchar_t *path, char **out_data) {
    HANDLE file = INVALID_HANDLE_VALUE;
    LARGE_INTEGER size = {0};
    DWORD read_bytes = 0;
    char *data = NULL;
    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return false;
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    data = (char *)calloc((size_t)size.QuadPart + 1, 1);
    if (!data) {
        CloseHandle(file);
        return false;
    }
    if (!ReadFile(file, data, (DWORD)size.QuadPart, &read_bytes, NULL)) {
        free(data);
        CloseHandle(file);
        return false;
    }
    CloseHandle(file);
    data[read_bytes] = '\0';
    if (read_bytes >= 3 &&
        (unsigned char)data[0] == 0xEF &&
        (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        memmove(data, data + 3, read_bytes - 2);
    }
    *out_data = data;
    return true;
}

static char *wide_to_utf8_dup(const wchar_t *src) {
    int needed;
    char *dst;
    if (!src) src = L"";
    needed = WideCharToMultiByte(CP_UTF8, 0, src, -1, NULL, 0, NULL, NULL);
    if (needed <= 0) return strdup_local("", 0);
    dst = (char *)calloc((size_t)needed, 1);
    if (!dst) return NULL;
    WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, needed, NULL, NULL);
    return dst;
}

static bool buf_append(char **buf, size_t *len, size_t *cap, const char *text, size_t text_len) {
    if (*len + text_len + 1 > *cap) {
        size_t new_cap = (*cap == 0) ? 256 : (*cap * 2);
        while (*len + text_len + 1 > new_cap) new_cap *= 2;
        char *new_buf = (char *)realloc(*buf, new_cap);
        if (!new_buf) return false;
        *buf = new_buf;
        *cap = new_cap;
    }
    memcpy(*buf + *len, text, text_len);
    *len += text_len;
    (*buf)[*len] = '\0';
    return true;
}

static bool buf_append_str(char **buf, size_t *len, size_t *cap, const char *text) {
    return buf_append(buf, len, cap, text, strlen(text));
}

static bool buf_append_json_string(char **buf, size_t *len, size_t *cap, const wchar_t *value) {
    char *utf8 = wide_to_utf8_dup(value);
    const unsigned char *p;
    bool ok = true;
    if (!utf8) return false;
    if (!buf_append_str(buf, len, cap, "\"")) { free(utf8); return false; }
    for (p = (const unsigned char *)utf8; *p && ok; ++p) {
        char esc[8];
        switch (*p) {
            case '"': ok = buf_append_str(buf, len, cap, "\\\""); break;
            case '\\': ok = buf_append_str(buf, len, cap, "\\\\"); break;
            case '\n': ok = buf_append_str(buf, len, cap, "\\n"); break;
            case '\r': ok = buf_append_str(buf, len, cap, "\\r"); break;
            case '\t': ok = buf_append_str(buf, len, cap, "\\t"); break;
            default:
                if (*p < 0x20) {
                    sprintf_s(esc, sizeof(esc), "\\u%04x", *p);
                    ok = buf_append_str(buf, len, cap, esc);
                } else {
                    char one[2] = { (char)*p, '\0' };
                    ok = buf_append_str(buf, len, cap, one);
                }
                break;
        }
    }
    if (ok) ok = buf_append_str(buf, len, cap, "\"");
    free(utf8);
    return ok;
}

static bool buf_append_drawtext_json_string(char **buf, size_t *len, size_t *cap,
                                            const wchar_t *value) {
    size_t length = wcslen(value);
    size_t read;
    size_t written = 0;
    wchar_t *plain = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    bool ok;
    if (!plain) return false;
    for (read = 0; read < length; ++read) {
        plain[written++] = value[read];
        if (value[read] == L'&' && read + 1 < length && value[read + 1] == L'&') read++;
    }
    plain[written] = L'\0';
    ok = buf_append_json_string(buf, len, cap, plain);
    free(plain);
    return ok;
}

static bool write_all(HANDLE file, const void *data, size_t data_len) {
    const unsigned char *cursor = (const unsigned char *)data;
    while (data_len > 0) {
        DWORD chunk = data_len > MAXDWORD ? MAXDWORD : (DWORD)data_len;
        DWORD written = 0;
        if (!WriteFile(file, cursor, chunk, &written, NULL) || written == 0) return false;
        cursor += written;
        data_len -= written;
    }
    return true;
}

static bool write_file_utf8(const wchar_t *path, const char *data, size_t data_len) {
    wchar_t directory[MAX_PATH];
    wchar_t temp_path[MAX_PATH];
    wchar_t *slash;
    HANDLE file;
    bool ok;

    if (wcscpy_s(directory, ARRAY_COUNT(directory), path) != 0) return false;
    slash = wcsrchr(directory, L'\\');
    if (!slash) slash = wcsrchr(directory, L'/');
    if (slash) {
        *slash = L'\0';
        if (!directory[0]) wcscpy_s(directory, ARRAY_COUNT(directory), L"\\");
    } else {
        wcscpy_s(directory, ARRAY_COUNT(directory), L".");
    }
    if (!GetTempFileNameW(directory, L"lbx", 0, temp_path)) return false;

    file = CreateFileW(temp_path, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        DeleteFileW(temp_path);
        return false;
    }
    ok = write_all(file, data, data_len) && FlushFileBuffers(file);
    if (!CloseHandle(file)) ok = false;
    if (ok) {
        ok = MoveFileExW(temp_path, path,
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    }
    if (!ok) DeleteFileW(temp_path);
    return ok;
}

bool save_entries_to_file(const wchar_t *config_path, const EntryList *entries) {
    char *buf = NULL;
    size_t len = 0, cap = 0;
    int i;
    bool ok = true;

    ok = buf_append_str(&buf, &len, &cap, "[\r\n");
    for (i = 0; ok && i < entries->count; ++i) {
        const Entry *entry = &entries->items[i];
        int j;
        char sort_order_text[32];
        ok = ok && buf_append_str(&buf, &len, &cap, "  {\r\n    \"title\": ");
        ok = ok && buf_append_drawtext_json_string(&buf, &len, &cap, entry->title);
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"description\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->description);
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"category\": ");
        ok = ok && buf_append_drawtext_json_string(&buf, &len, &cap, entry->category);
        sprintf_s(sort_order_text, sizeof(sort_order_text),
                  ",\r\n    \"sortOrder\": %d", entry->sort_order);
        ok = ok && buf_append_str(&buf, &len, &cap, sort_order_text);
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"command\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->command);
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"arguments\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->arguments);
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"script\": [");
        for (j = 0; ok && j < entry->script_count; ++j) {
            if (j > 0) ok = ok && buf_append_str(&buf, &len, &cap, ", ");
            ok = ok && buf_append_json_string(&buf, &len, &cap, entry->script_lines[j]);
        }
        ok = ok && buf_append_str(&buf, &len, &cap, "],\r\n    \"scriptFile\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->script_file);
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"rssUrl\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->rss_url ? entry->rss_url : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"cardType\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->card_type ? entry->card_type : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"promptLabel\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->prompt_label ? entry->prompt_label : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"promptDefault\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->prompt_default ? entry->prompt_default : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"primaryLabel\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->primary_label ? entry->primary_label : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"secondaryLabel\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->secondary_label ? entry->secondary_label : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"secondaryCommand\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->secondary_command ? entry->secondary_command : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"secondaryArguments\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->secondary_arguments ? entry->secondary_arguments : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"sound\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->sound ? entry->sound : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"successSound\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->success_sound ? entry->success_sound : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"failureSound\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->failure_sound ? entry->failure_sound : L"");
        ok = ok && buf_append_str(&buf, &len, &cap, ",\r\n    \"workingDirectory\": ");
        ok = ok && buf_append_json_string(&buf, &len, &cap, entry->working_directory);
        ok = ok && buf_append_str(&buf, &len, &cap, entry->run_hidden ? ",\r\n    \"runHidden\": true" : ",\r\n    \"runHidden\": false");
        ok = ok && buf_append_str(&buf, &len, &cap, entry->keep_open ? ",\r\n    \"keepOpen\": true" : ",\r\n    \"keepOpen\": false");
        ok = ok && buf_append_str(&buf, &len, &cap, entry->elevated ? ",\r\n    \"requiresAdmin\": true" : ",\r\n    \"requiresAdmin\": false");
        ok = ok && buf_append_str(&buf, &len, &cap, entry->confirm_before_launch ? ",\r\n    \"confirmBeforeLaunch\": true\r\n  }" : ",\r\n    \"confirmBeforeLaunch\": false\r\n  }");
        ok = ok && buf_append_str(&buf, &len, &cap, (i + 1 < entries->count) ? ",\r\n" : "\r\n");
    }
    ok = ok && buf_append_str(&buf, &len, &cap, "]\r\n");

    if (ok) ok = write_file_utf8(config_path, buf, len);
    free(buf);
    return ok;
}

JsonLoadStatus load_entries_from_file(const wchar_t *config_path, EntryList *out_entries) {
    char *json = NULL;
    EntryList new_list = {0};
    if (!read_file_utf8(config_path, &json)) {
        return JSON_LOAD_READ_ERROR;
    }
    if (!parse_entries_json(json, &new_list)) {
        free(json);
        free_entries(&new_list);
        return JSON_LOAD_PARSE_ERROR;
    }
    free(json);
    if (new_list.count == 0) {
        free_entries(&new_list);
        return JSON_LOAD_EMPTY;
    }
    free_entries(out_entries);
    *out_entries = new_list;
    return JSON_LOAD_OK;
}
