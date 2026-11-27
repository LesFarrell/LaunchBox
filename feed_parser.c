#include "feed_parser.h"

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <wchar.h>
#include <wctype.h>

static wchar_t *decode_utf16(const unsigned char *bytes, size_t length,
                             size_t offset, bool big_endian) {
    size_t byte_count;
    size_t unit_count;
    size_t i;
    wchar_t *text;
    if (offset > length) return NULL;
    byte_count = length - offset;
    if ((byte_count & 1) != 0) return NULL;
    unit_count = byte_count / 2;
    text = (wchar_t *)calloc(unit_count + 1, sizeof(wchar_t));
    if (!text) return NULL;
    for (i = 0; i < unit_count; ++i) {
        unsigned char first = bytes[offset + i * 2];
        unsigned char second = bytes[offset + i * 2 + 1];
        uint16_t unit = big_endian
            ? (uint16_t)(((uint16_t)first << 8) | second)
            : (uint16_t)(((uint16_t)second << 8) | first);
        text[i] = (wchar_t)unit;
    }
    text[unit_count] = L'\0';
    return text;
}

wchar_t *decode_feed_document(const unsigned char *bytes, size_t length) {
    size_t offset = 0;
    int source_length;
    int needed;
    wchar_t *text;
    if (!bytes || length == 0) return NULL;

    if (length >= 4 && bytes[0] == 0x00 && bytes[1] == 0x00 &&
        bytes[2] == 0xFE && bytes[3] == 0xFF) return NULL;
    if (length >= 4 && bytes[0] == 0xFF && bytes[1] == 0xFE &&
        bytes[2] == 0x00 && bytes[3] == 0x00) return NULL;

    if (length >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        return decode_utf16(bytes, length, 2, false);
    }
    if (length >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF) {
        return decode_utf16(bytes, length, 2, true);
    }
    if (length >= 4 && bytes[0] == L'<' && bytes[1] == 0x00 &&
        bytes[2] == L'?' && bytes[3] == 0x00) {
        return decode_utf16(bytes, length, 0, false);
    }
    if (length >= 4 && bytes[0] == 0x00 && bytes[1] == L'<' &&
        bytes[2] == 0x00 && bytes[3] == L'?') {
        return decode_utf16(bytes, length, 0, true);
    }

    if (length >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        offset = 3;
    }
    if (length - offset > INT_MAX) return NULL;
    source_length = (int)(length - offset);
    needed = MultiByteToWideChar(CP_UTF8, 0, (const char *)bytes + offset,
                                 source_length, NULL, 0);
    if (needed <= 0) return NULL;
    text = (wchar_t *)calloc((size_t)needed + 1, sizeof(wchar_t));
    if (!text) return NULL;
    if (!MultiByteToWideChar(CP_UTF8, 0, (const char *)bytes + offset,
                             source_length, text, needed)) {
        free(text);
        return NULL;
    }
    text[needed] = L'\0';
    return text;
}

/* XML 1.0 Char production: #x9 | #xA | #xD | [#x20-#xD7FF] | [#xE000-#xFFFD] | [#x10000-#x10FFFF] */
static bool is_xml_char(uint32_t value) {
    if (value == 0x9U || value == 0xAU || value == 0xDU) return true;
    if (value >= 0x20U && value <= 0xD7FFU) return true;
    if (value >= 0xE000U && value <= 0xFFFDU) return true;
    return value >= 0x10000U && value <= 0x10FFFFU;
}

static wchar_t *decode_xml_text(const wchar_t *src, size_t len) {
    wchar_t *out;
    size_t i = 0;
    size_t written = 0;
    while (len > 0 && iswspace(*src)) {
        src++;
        len--;
    }
    while (len > 0 && iswspace(src[len - 1])) len--;
    if (len >= 12 && wcsncmp(src, L"<![CDATA[", 9) == 0 &&
        wcsncmp(src + len - 3, L"]]>", 3) == 0) {
        src += 9;
        len -= 12;
    }
    out = (wchar_t *)calloc(len + 1, sizeof(wchar_t));
    if (!out) return NULL;
    while (i < len) {
        if (src[i] == L'&') {
            const wchar_t *replacement = NULL;
            size_t consumed = 0;
            if (i + 5 <= len && wcsncmp(src + i, L"&amp;", 5) == 0) { replacement = L"&"; consumed = 5; }
            else if (i + 6 <= len && wcsncmp(src + i, L"&quot;", 6) == 0) { replacement = L"\""; consumed = 6; }
            else if (i + 6 <= len && wcsncmp(src + i, L"&apos;", 6) == 0) { replacement = L"'"; consumed = 6; }
            else if (i + 4 <= len && wcsncmp(src + i, L"&lt;", 4) == 0) { replacement = L"<"; consumed = 4; }
            else if (i + 4 <= len && wcsncmp(src + i, L"&gt;", 4) == 0) { replacement = L">"; consumed = 4; }
            if (replacement) {
                out[written++] = replacement[0];
                i += consumed;
                continue;
            }
            if (i + 3 < len && src[i + 1] == L'#') {
                size_t cursor = i + 2;
                unsigned int base = 10;
                uint32_t value = 0;
                bool has_digit = false;
                bool valid = true;
                if (cursor < len && (src[cursor] == L'x' || src[cursor] == L'X')) {
                    base = 16;
                    cursor++;
                }
                while (cursor < len && src[cursor] != L';') {
                    unsigned int digit;
                    wchar_t ch = src[cursor];
                    if (ch >= L'0' && ch <= L'9') digit = (unsigned int)(ch - L'0');
                    else if (base == 16 && ch >= L'a' && ch <= L'f') digit = 10U + (unsigned int)(ch - L'a');
                    else if (base == 16 && ch >= L'A' && ch <= L'F') digit = 10U + (unsigned int)(ch - L'A');
                    else { valid = false; break; }
                    if (digit >= base || value > (0x10FFFFU - digit) / base) {
                        valid = false;
                        break;
                    }
                    value = value * base + digit;
                    has_digit = true;
                    cursor++;
                }
                if (valid && has_digit && cursor < len && src[cursor] == L';' &&
                    is_xml_char(value)) {
                    if (value <= 0xFFFFU) {
                        out[written++] = (wchar_t)value;
                    } else {
                        value -= 0x10000U;
                        out[written++] = (wchar_t)(0xD800U + (value >> 10));
                        out[written++] = (wchar_t)(0xDC00U + (value & 0x3FFU));
                    }
                    i = cursor + 1;
                    continue;
                }
            }
        }
        out[written++] = src[i++];
    }
    out[written] = L'\0';
    return out;
}

static bool begins_html_tag(const wchar_t *text) {
    wchar_t next = text[1];
    return next == L'/' || next == L'!' || next == L'?' || iswalpha(next);
}

static wchar_t *strip_html_markup(const wchar_t *text) {
    size_t length;
    size_t read = 0;
    size_t written = 0;
    wchar_t *out;
    if (!text) return NULL;
    length = wcslen(text);
    out = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (!out) return NULL;
    while (read < length) {
        if (text[read] == L'<' && begins_html_tag(text + read)) {
            wchar_t quote = L'\0';
            read++;
            while (read < length) {
                wchar_t ch = text[read++];
                if (quote) {
                    if (ch == quote) quote = L'\0';
                } else if (ch == L'\'' || ch == L'\"') {
                    quote = ch;
                } else if (ch == L'>') {
                    break;
                }
            }
            continue;
        }
        out[written++] = text[read++];
    }
    out[written] = L'\0';
    return out;
}

static bool is_tag_boundary(wchar_t ch) {
    return ch == L'>' || ch == L'/' || iswspace(ch);
}

static const wchar_t *find_open_tag(const wchar_t *cursor, const wchar_t *limit,
                                    const wchar_t *tag) {
    wchar_t pattern[40];
    const wchar_t *found;
    swprintf(pattern, sizeof(pattern) / sizeof(pattern[0]), L"<%ls", tag);
    found = cursor;
    while ((found = wcsstr(found, pattern)) != NULL && (!limit || found < limit)) {
        wchar_t next = found[wcslen(pattern)];
        if (is_tag_boundary(next)) return found;
        found++;
    }
    return NULL;
}

static wchar_t *extract_xml_tag(const wchar_t *block, const wchar_t *limit,
                                const wchar_t *tag) {
    wchar_t close_tag[40];
    const wchar_t *open = find_open_tag(block, limit, tag);
    const wchar_t *value;
    const wchar_t *close;
    if (!open) return NULL;
    value = wcschr(open, L'>');
    if (!value || value >= limit) return NULL;
    value++;
    swprintf(close_tag, sizeof(close_tag) / sizeof(close_tag[0]), L"</%ls>", tag);
    close = wcsstr(value, close_tag);
    if (!close || close > limit) return NULL;
    return decode_xml_text(value, (size_t)(close - value));
}

static bool is_attribute_boundary(wchar_t ch) {
    return ch == L'<' || ch == L'/' || iswspace(ch);
}

static wchar_t *extract_xml_attribute(const wchar_t *tag, const wchar_t *tag_end,
                                      const wchar_t *name) {
    size_t name_len = wcslen(name);
    const wchar_t *cursor = tag;
    while (cursor < tag_end) {
        const wchar_t *found = wcsstr(cursor, name);
        const wchar_t *value;
        wchar_t quote;
        if (!found || found + name_len >= tag_end) return NULL;
        if (found > tag && !is_attribute_boundary(found[-1])) {
            cursor = found + name_len;
            continue;
        }
        value = found + name_len;
        while (value < tag_end && iswspace(*value)) value++;
        if (value >= tag_end || *value != L'=') {
            cursor = found + name_len;
            continue;
        }
        value++;
        while (value < tag_end && iswspace(*value)) value++;
        if (value >= tag_end || (*value != L'\'' && *value != L'\"')) return NULL;
        quote = *value++;
        {
            const wchar_t *end = value;
            while (end < tag_end && *end != quote) end++;
            if (end >= tag_end) return NULL;
            return decode_xml_text(value, (size_t)(end - value));
        }
    }
    return NULL;
}

static wchar_t *extract_atom_link(const wchar_t *block, const wchar_t *limit,
                                  const wchar_t *link_tag) {
    const wchar_t *cursor = block;
    wchar_t *fallback = NULL;
    while (cursor < limit) {
        const wchar_t *open = find_open_tag(cursor, limit, link_tag);
        const wchar_t *tag_end;
        wchar_t *href;
        wchar_t *rel;
        if (!open) break;
        tag_end = wcschr(open, L'>');
        if (!tag_end || tag_end > limit) break;
        href = extract_xml_attribute(open, tag_end, L"href");
        rel = extract_xml_attribute(open, tag_end, L"rel");
        if (href && href[0]) {
            if (!rel || !rel[0] || _wcsicmp(rel, L"alternate") == 0) {
                free(rel);
                free(fallback);
                return href;
            }
            if (!fallback) fallback = href;
            else free(href);
        } else {
            free(href);
        }
        free(rel);
        cursor = tag_end + 1;
    }
    return fallback;
}

static int parse_blocks(const wchar_t *xml, const wchar_t *block_tag,
                        const wchar_t *title_tag, const wchar_t *link_tag,
                        bool atom, wchar_t **titles, wchar_t **links, int max_items) {
    wchar_t close_tag[40];
    const wchar_t *cursor = xml;
    int count = 0;
    swprintf(close_tag, sizeof(close_tag) / sizeof(close_tag[0]), L"</%ls>", block_tag);
    while (count < max_items) {
        const wchar_t *item = find_open_tag(cursor, NULL, block_tag);
        const wchar_t *body;
        const wchar_t *end;
        wchar_t *title;
        wchar_t *link;
        if (!item) break;
        body = wcschr(item, L'>');
        if (!body) break;
        body++;
        end = wcsstr(body, close_tag);
        if (!end) break;
        title = extract_xml_tag(body, end, title_tag);
        if (title) {
            wchar_t *plain_title = strip_html_markup(title);
            free(title);
            title = plain_title;
            if (title) {
                /* Second decode handles double-escaped feeds (&amp;#039;). Its output is
                   not markup-stripped: any '<' it produces was escaped text, not a tag. */
                wchar_t *decoded_title = decode_xml_text(title, wcslen(title));
                free(title);
                title = decoded_title;
            }
        }
        link = atom ? extract_atom_link(body, end, link_tag)
                    : extract_xml_tag(body, end, link_tag);
        if (title && title[0] && link && link[0]) {
            titles[count] = title;
            links[count] = link;
            count++;
        } else {
            free(title);
            free(link);
        }
        cursor = end + wcslen(close_tag);
    }
    return count;
}

/* Feed links are untrusted: only allow absolute http(s) URLs with a host and no
   control characters, so ShellExecute can't be pointed at local/UNC files or
   other protocol handlers. */
bool is_openable_feed_link(const wchar_t *link) {
    size_t prefix_len;
    const wchar_t *cursor;
    if (!link) return false;
    if (_wcsnicmp(link, L"https://", 8) == 0) prefix_len = 8;
    else if (_wcsnicmp(link, L"http://", 7) == 0) prefix_len = 7;
    else return false;
    if (link[prefix_len] == L'\0' || link[prefix_len] == L'/' || link[prefix_len] == L'\\') {
        return false;
    }
    for (cursor = link; *cursor; ++cursor) {
        if (*cursor < 0x20 || *cursor == 0x7F) return false;
    }
    return true;
}

int parse_feed_items(const wchar_t *xml, wchar_t **titles, wchar_t **links, int max_items) {
    int count;
    if (!xml || !titles || !links || max_items <= 0) return 0;
    count = parse_blocks(xml, L"item", L"title", L"link", false,
                         titles, links, max_items);
    if (count == 0) {
        count = parse_blocks(xml, L"entry", L"title", L"link", true,
                             titles, links, max_items);
    }
    if (count == 0) {
        count = parse_blocks(xml, L"atom:entry", L"atom:title", L"atom:link", true,
                             titles, links, max_items);
    }
    return count;
}
