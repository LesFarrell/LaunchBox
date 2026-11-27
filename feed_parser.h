#ifndef FEED_PARSER_H
#define FEED_PARSER_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

wchar_t *decode_feed_document(const unsigned char *bytes, size_t length);
int parse_feed_items(const wchar_t *xml, wchar_t **titles, wchar_t **links, int max_items);
bool is_openable_feed_link(const wchar_t *link);

#endif
