#include "feed_parser.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define TEST_MAX_ITEMS 4

static void free_items(wchar_t **titles, wchar_t **links) {
    int i;
    for (i = 0; i < TEST_MAX_ITEMS; ++i) {
        free(titles[i]);
        free(links[i]);
        titles[i] = NULL;
        links[i] = NULL;
    }
}

static int expect_feed(const wchar_t *name, const wchar_t *xml, int expected_count,
                       const wchar_t *expected_title, const wchar_t *expected_link) {
    wchar_t *titles[TEST_MAX_ITEMS] = {0};
    wchar_t *links[TEST_MAX_ITEMS] = {0};
    int count = parse_feed_items(xml, titles, links, TEST_MAX_ITEMS);
    int passed = count == expected_count && count > 0 &&
                 wcscmp(titles[0], expected_title) == 0 &&
                 wcscmp(links[0], expected_link) == 0;
    if (!passed) {
        fwprintf(stderr, L"FAILED: %ls (count=%d, title=%ls, link=%ls)\n",
                 name, count, count > 0 ? titles[0] : L"<none>",
                 count > 0 ? links[0] : L"<none>");
    }
    free_items(titles, links);
    return passed ? 0 : 1;
}

static unsigned char *encode_utf16(const wchar_t *text, bool big_endian, bool bom,
                                   size_t *length) {
    size_t unit_count = wcslen(text);
    size_t offset = bom ? 2 : 0;
    size_t i;
    unsigned char *bytes = (unsigned char *)calloc(offset + unit_count * 2, 1);
    if (!bytes) return NULL;
    if (bom) {
        bytes[0] = big_endian ? 0xFE : 0xFF;
        bytes[1] = big_endian ? 0xFF : 0xFE;
    }
    for (i = 0; i < unit_count; ++i) {
        unsigned short unit = (unsigned short)text[i];
        bytes[offset + i * 2] = big_endian ? (unsigned char)(unit >> 8)
                                               : (unsigned char)(unit & 0xFF);
        bytes[offset + i * 2 + 1] = big_endian ? (unsigned char)(unit & 0xFF)
                                                   : (unsigned char)(unit >> 8);
    }
    *length = offset + unit_count * 2;
    return bytes;
}

static int expect_encoded_feed(const wchar_t *name, const wchar_t *xml,
                               bool big_endian, bool bom) {
    wchar_t *titles[TEST_MAX_ITEMS] = {0};
    wchar_t *links[TEST_MAX_ITEMS] = {0};
    size_t length = 0;
    unsigned char *bytes = encode_utf16(xml, big_endian, bom, &length);
    wchar_t *decoded;
    int count;
    int passed;
    if (!bytes) return 1;
    decoded = decode_feed_document(bytes, length);
    free(bytes);
    count = decoded ? parse_feed_items(decoded, titles, links, TEST_MAX_ITEMS) : 0;
    passed = count == 1 && wcscmp(titles[0], L"Unicode \x03A9") == 0 &&
             wcscmp(links[0], L"https://example.com/unicode") == 0;
    if (!passed) {
        fwprintf(stderr, L"FAILED: %ls (count=%d, title=%ls)\n",
                 name, count, count > 0 ? titles[0] : L"<none>");
    }
    free(decoded);
    free_items(titles, links);
    return passed ? 0 : 1;
}

static int expect_utf8_feed(void) {
    static const unsigned char xml[] =
        "\xEF\xBB\xBF<rss><channel><item><title>Unicode \xCE\xA9</title>"
        "<link>https://example.com/utf8</link></item></channel></rss>";
    wchar_t *titles[TEST_MAX_ITEMS] = {0};
    wchar_t *links[TEST_MAX_ITEMS] = {0};
    wchar_t *decoded = decode_feed_document(xml, sizeof(xml) - 1);
    int count = decoded ? parse_feed_items(decoded, titles, links, TEST_MAX_ITEMS) : 0;
    int passed = count == 1 && wcscmp(titles[0], L"Unicode \x03A9") == 0 &&
                 wcscmp(links[0], L"https://example.com/utf8") == 0;
    if (!passed) fwprintf(stderr, L"FAILED: UTF-8 regression (count=%d)\n", count);
    free(decoded);
    free_items(titles, links);
    return passed ? 0 : 1;
}

int main(void) {
    int failures = 0;
    failures += expect_feed(
        L"RSS",
        L"<rss><channel><item><title>One &amp; Two</title>"
        L"<link>https://example.com/rss</link></item></channel></rss>",
        1, L"One & Two", L"https://example.com/rss");
    failures += expect_feed(
        L"RSS title HTML",
        L"<rss><channel><item><title><![CDATA[<b>Security</b> &amp; <em>Updates</em>]]></title>"
        L"<link>https://example.com/html</link></item></channel></rss>",
        1, L"Security & Updates", L"https://example.com/html");
    failures += expect_feed(
        L"Atom",
        L"<feed xmlns=\"http://www.w3.org/2005/Atom\"><entry>"
        L"<title>Atom &amp; XML</title>"
        L"<link href=\"https://example.com/atom?a=1&amp;b=2\"/>"
        L"</entry></feed>",
        1, L"Atom & XML", L"https://example.com/atom?a=1&b=2");
    failures += expect_feed(
        L"Atom escaped title HTML",
        L"<feed><entry><title>&lt;strong&gt;Atom&lt;/strong&gt; news</title>"
        L"<link href=\"https://example.com/atom-html\"/></entry></feed>",
        1, L"Atom news", L"https://example.com/atom-html");
    failures += expect_feed(
        L"Title comparison symbols",
        L"<feed><entry><title>2 &lt; 3 and 5 &gt; 4</title>"
        L"<link href=\"https://example.com/comparison\"/></entry></feed>",
        1, L"2 < 3 and 5 > 4", L"https://example.com/comparison");
    failures += expect_feed(
        L"Atom alternate link",
        L"<feed><entry><title>Choose alternate</title>"
        L"<link rel=\"self\" href=\"https://example.com/feed/item\"/>"
        L"<link href='https://example.com/article' rel='alternate'/>"
        L"</entry></feed>",
        1, L"Choose alternate", L"https://example.com/article");
    failures += expect_feed(
        L"Prefixed Atom",
        L"<atom:feed><atom:entry><atom:title>Prefixed</atom:title>"
        L"<atom:link href=\"https://example.com/prefixed\"/>"
        L"</atom:entry></atom:feed>",
        1, L"Prefixed", L"https://example.com/prefixed");
    failures += expect_encoded_feed(
        L"UTF-16LE with BOM",
        L"<?xml version=\"1.0\" encoding=\"UTF-16\"?><feed><entry>"
        L"<title>Unicode \x03A9</title>"
        L"<link href=\"https://example.com/unicode\"/>"
        L"</entry></feed>",
        false, true);
    failures += expect_encoded_feed(
        L"UTF-16LE without BOM",
        L"<?xml version=\"1.0\" encoding=\"UTF-16LE\"?><feed><entry>"
        L"<title>Unicode \x03A9</title>"
        L"<link href=\"https://example.com/unicode\"/>"
        L"</entry></feed>",
        false, false);
    failures += expect_encoded_feed(
        L"UTF-16BE with BOM",
        L"<?xml version=\"1.0\" encoding=\"UTF-16\"?><feed><entry>"
        L"<title>Unicode \x03A9</title>"
        L"<link href=\"https://example.com/unicode\"/>"
        L"</entry></feed>",
        true, true);
    failures += expect_encoded_feed(
        L"UTF-16BE without BOM",
        L"<?xml version=\"1.0\" encoding=\"UTF-16BE\"?><feed><entry>"
        L"<title>Unicode \x03A9</title>"
        L"<link href=\"https://example.com/unicode\"/>"
        L"</entry></feed>",
        true, false);
    failures += expect_utf8_feed();
    if (failures) return 1;
    puts("Feed parser tests passed");
    return 0;
}
