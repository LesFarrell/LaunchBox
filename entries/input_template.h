#ifndef LAUNCHER_INPUT_TEMPLATE_H
#define LAUNCHER_INPUT_TEMPLATE_H

#include <wchar.h>

/* Replaces every {input} token with input. The caller owns the result. */
wchar_t *input_template_expand(const wchar_t *source, const wchar_t *input);

#endif
