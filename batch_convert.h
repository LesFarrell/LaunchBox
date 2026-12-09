#ifndef LAUNCHER_BATCH_CONVERT_H
#define LAUNCHER_BATCH_CONVERT_H

#include <stdbool.h>
#include <wchar.h>

typedef void (*BatchConversionErrorReporter)(const wchar_t *title,
                                             const wchar_t *message);

/* Converts the supported batch subset into newly allocated PowerShell lines.
   The caller owns the returned array and each line. */
bool convert_batch_to_powershell(const wchar_t **source_lines, int source_count,
                                 wchar_t ***out_lines, int *out_count,
                                 BatchConversionErrorReporter report_error);

#endif
