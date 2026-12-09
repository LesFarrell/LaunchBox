#include "batch_convert.h"

#include <windows.h>
#include <shlwapi.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>

#pragma comment(lib, "shlwapi.lib")

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* ── Batch-to-PowerShell conversion ──────────────────────────────────────── */
/*
 * Converts a bounded subset of batch syntax to equivalent PowerShell so a
 * dropped .bat becomes a "script" entry backed by a converted .ps1 file in
 * the scripts folder (like a dropped .ps1). This is
 * a structural transpiler, not line-by-line substitution: labels are
 * classified as either subroutines (referenced via "call :X" — emitted as
 * PowerShell functions) or retry-loops (a label whose body ends in an
 * "if <cond> goto SelfLabel" — emitted as a labeled "while ($true) {...}"
 * with break/continue, since PowerShell labels are only valid on loops).
 * Anything outside the recognized subset refuses the whole conversion
 * rather than guessing — see convert_batch_to_powershell()'s failure path.
 */

static wchar_t *batch_wcsdup(const wchar_t *source) {
    size_t length;
    wchar_t *copy;
    if (!source) return NULL;
    length = wcslen(source);
    copy = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
    if (copy) wcscpy_s(copy, length + 1, source);
    return copy;
}

typedef struct {
    wchar_t **lines;
    int count;
    int cap;
} PsLineBuf;

static bool ps_buf_push(PsLineBuf *buf, const wchar_t *line) {
    if (buf->count == buf->cap) {
        int new_cap = buf->cap == 0 ? 32 : buf->cap * 2;
        wchar_t **grown = (wchar_t **)realloc(buf->lines, (size_t)new_cap * sizeof(wchar_t *));
        if (!grown) return false;
        buf->lines = grown;
        buf->cap = new_cap;
    }
    buf->lines[buf->count] = batch_wcsdup(line);
    if (!buf->lines[buf->count]) return false;
    buf->count++;
    return true;
}

static void ps_buf_free(PsLineBuf *buf) {
    int i;
    for (i = 0; i < buf->count; ++i) free(buf->lines[i]);
    free(buf->lines);
    buf->lines = NULL;
    buf->count = 0;
    buf->cap = 0;
}

static bool ps_buf_pushf(PsLineBuf *buf, const wchar_t *fmt, ...) {
    wchar_t tmp[1024];
    va_list args;
    va_start(args, fmt);
    vswprintf(tmp, ARRAY_COUNT(tmp), fmt, args);
    va_end(args);
    return ps_buf_push(buf, tmp);
}

static const wchar_t *bat_skip_ws(const wchar_t *s) {
    while (*s == L' ' || *s == L'\t') s++;
    return s;
}

static void bat_trim_copy(wchar_t *dst, size_t dst_count, const wchar_t *src) {
    const wchar_t *start = bat_skip_ws(src);
    size_t len = wcslen(start);
    while (len > 0 && (start[len - 1] == L' ' || start[len - 1] == L'\t' || start[len - 1] == L'\r')) len--;
    if (len >= dst_count) len = dst_count - 1;
    wcsncpy_s(dst, dst_count, start, len);
}

static bool bat_starts_with_i(const wchar_t *s, const wchar_t *prefix) {
    size_t len = wcslen(prefix);
    return _wcsnicmp(s, prefix, len) == 0;
}

static bool bat_is_blank_or_comment(const wchar_t *trimmed) {
    return trimmed[0] == L'\0' || bat_starts_with_i(trimmed, L"rem ") || wcscmp(trimmed, L"rem") == 0 ||
           bat_starts_with_i(trimmed, L"::");
}

/* Rewrites %1..%9 (positional args) and %VAR% into PowerShell $ form. Inside
   a function scope, %N becomes $pN to match the "param($p1, $p2, ...)"
   signature emitted for converted subroutines; at top level (no positional
   parameters exist) it becomes $N unchanged, which will simply be an
   unbound variable if the source script never actually defines it there. */
static void bat_rewrite_vars(const wchar_t *src, wchar_t *dst, size_t dst_count, bool in_function_scope) {
    size_t di = 0;
    const wchar_t *p = src;
    while (*p && di + 1 < dst_count) {
        if (*p == L'%' && iswdigit(p[1])) {
            dst[di++] = L'$';
            if (in_function_scope && di + 1 < dst_count) dst[di++] = L'p';
            dst[di++] = p[1];
            p += 2;
        } else if (*p == L'%') {
            const wchar_t *close = wcschr(p + 1, L'%');
            if (close && close > p + 1) {
                size_t name_len = (size_t)(close - (p + 1));
                if (di + 1 + name_len < dst_count) {
                    dst[di++] = L'$';
                    wcsncpy_s(dst + di, dst_count - di, p + 1, name_len);
                    di += name_len;
                }
                p = close + 1;
            } else {
                dst[di++] = *p++;
            }
        } else {
            dst[di++] = *p++;
        }
    }
    dst[di] = L'\0';
}

/* Extracts the label name from a "goto Name" / "call :Name" / ":Name" fragment. */
static void bat_extract_label_name(const wchar_t *src, wchar_t *dst, size_t dst_count) {
    wchar_t tmp[256];
    size_t len;
    bat_trim_copy(tmp, ARRAY_COUNT(tmp), src);
    len = wcslen(tmp);
    while (len > 0 && (iswspace(tmp[len - 1]) || tmp[len - 1] == L')')) len--;
    tmp[len] = L'\0';
    if (len >= dst_count) len = dst_count - 1;
    wcsncpy_s(dst, dst_count, tmp, len);
}

/* Like bat_extract_label_name(), but for "call :Label arg1 arg2" — stops at
   the first whitespace instead of only trimming trailing whitespace, since
   a call line may carry arguments after the label name. */
static void bat_extract_call_label(const wchar_t *src, wchar_t *dst, size_t dst_count) {
    const wchar_t *start = bat_skip_ws(src);
    size_t len = 0;
    while (start[len] && !iswspace(start[len])) len++;
    if (len >= dst_count) len = dst_count - 1;
    wcsncpy_s(dst, dst_count, start, len);
}

typedef enum { BLOCK_TOPLEVEL, BLOCK_FUNCTION, BLOCK_LOOP } BlockKind;

typedef struct {
    wchar_t label[128];   /* empty for the top-level block */
    int start;             /* first line index of the block body (after the label line) */
    int end;               /* one past the last line index belonging to this block */
    BlockKind kind;
    int self_goto_line;    /* index of the "goto <own label>" line, for BLOCK_LOOP; -1 otherwise */
    bool merged_into_prev;  /* true if this block's body was folded into the previous block via fallthrough */
    bool is_function_scope; /* true if this block runs inside a function's param($p1..) scope */
} BatBlock;

/* Does this trimmed line consist of "goto <label>" (optionally inside a "( ... )")? */
static bool bat_line_is_goto_to(const wchar_t *trimmed, const wchar_t *label) {
    wchar_t target[256];
    if (!bat_starts_with_i(trimmed, L"goto ")) return false;
    bat_extract_label_name(trimmed + 5, target, ARRAY_COUNT(target));
    return _wcsicmp(target, label) == 0;
}

/*
 * Splits the file into a top-level block plus one block per label, then
 * classifies each label block as a subroutine (called via "call :X") or a
 * self-loop (its body contains "goto <own label>" and is never called).
 * A label matching neither shape — or matching both — fails the conversion.
 */
static bool bat_segment_blocks(const wchar_t **lines, int count, BatBlock **out_blocks, int *out_block_count,
                                wchar_t *fail_reason, size_t fail_reason_count) {
    BatBlock *blocks = NULL;
    int block_count = 0;
    int block_cap = 0;
    int i;

    for (i = 0; i <= count; ++i) {
        wchar_t trimmed[1024];
        bool is_label = false;
        if (i < count) {
            bat_trim_copy(trimmed, ARRAY_COUNT(trimmed), lines[i]);
            is_label = (trimmed[0] == L':' && trimmed[1] != L'\0' && trimmed[1] != L':');
        }
        if (is_label || i == count) {
            if (block_count == block_cap) {
                int new_cap = block_cap == 0 ? 8 : block_cap * 2;
                BatBlock *grown = (BatBlock *)realloc(blocks, (size_t)new_cap * sizeof(BatBlock));
                if (!grown) { free(blocks); return false; }
                blocks = grown;
                block_cap = new_cap;
            }
            if (block_count > 0) blocks[block_count - 1].end = i;
            if (i < count) {
                memset(&blocks[block_count], 0, sizeof(BatBlock));
                bat_extract_label_name(trimmed + 1, blocks[block_count].label, ARRAY_COUNT(blocks[block_count].label));
                blocks[block_count].start = i + 1;
                blocks[block_count].self_goto_line = -1;
                block_count++;
            }
        }
    }

    /* Insert a synthetic top-level block covering lines before the first label. */
    {
        int first_label_line = (block_count > 0) ? blocks[0].start - 1 : count;
        BatBlock top;
        memset(&top, 0, sizeof(top));
        top.label[0] = L'\0';
        top.start = 0;
        top.end = first_label_line;
        top.kind = BLOCK_TOPLEVEL;
        top.self_goto_line = -1;
        BatBlock *grown = (BatBlock *)realloc(
            blocks, (size_t)(block_count + 1) * sizeof(BatBlock));
        if (!grown) {
            free(blocks);
            return false;
        }
        blocks = grown;
        memmove(blocks + 1, blocks, (size_t)block_count * sizeof(BatBlock));
        blocks[0] = top;
        block_count++;
    }

    for (i = 1; i < block_count; ++i) {
        int j;
        bool called = false;
        int self_goto = -1;
        for (j = 0; j < count; ++j) {
            wchar_t trimmed[1024];
            bat_trim_copy(trimmed, ARRAY_COUNT(trimmed), lines[j]);
            if (bat_starts_with_i(trimmed, L"call :")) {
                wchar_t target[256];
                bat_extract_call_label(trimmed + 6, target, ARRAY_COUNT(target));
                if (_wcsicmp(target, blocks[i].label) == 0) called = true;
            }
            if (j >= blocks[i].start && j < blocks[i].end && bat_line_is_goto_to(trimmed, blocks[i].label)) {
                self_goto = j;
            }
        }
        if (called && self_goto >= 0) {
            swprintf(fail_reason, fail_reason_count,
                     L"Label \"%ls\" is both called and self-looping — ambiguous, not supported.", blocks[i].label);
            free(blocks);
            return false;
        }
        if (called) {
            blocks[i].kind = BLOCK_FUNCTION;
        } else if (self_goto >= 0) {
            blocks[i].kind = BLOCK_LOOP;
            blocks[i].self_goto_line = self_goto;
        } else {
            swprintf(fail_reason, fail_reason_count,
                     L"Label \"%ls\" is never called and never loops — unsupported goto/label usage.", blocks[i].label);
            free(blocks);
            return false;
        }
    }

    /*
     * Batch has no real block nesting — falling off the end of one label's
     * body runs straight into the next label. A BLOCK_LOOP label that is
     * never called on its own and whose body starts exactly where the
     * previous block ends is reached only via that fallthrough, so its body
     * logically belongs inside whatever the previous block is (a function
     * or another loop). Merge it in rather than emitting it as an
     * unreachable sibling. If the previous block's last real statement is
     * an explicit exit, the fallthrough never happens and merging would
     * silently attach dead code to a case that shouldn't be reached — treat
     * that shape as unsupported instead of guessing.
     */
    for (i = 2; i < block_count; ++i) {
        BatBlock *prev = &blocks[i - 1];
        BatBlock *cur = &blocks[i];
        int last;
        wchar_t last_trimmed[1024] = L"";
        if (cur->kind != BLOCK_LOOP) continue;
        if (cur->start - 1 != prev->end) continue; /* not immediately after prev's label line */
        if (prev->merged_into_prev) continue;

        for (last = prev->end - 1; last >= prev->start; --last) {
            bat_trim_copy(last_trimmed, ARRAY_COUNT(last_trimmed), lines[last]);
            if (!bat_is_blank_or_comment(last_trimmed)) break;
        }
        if (last_trimmed[0] != L'\0' &&
            (bat_starts_with_i(last_trimmed, L"exit /b") || bat_starts_with_i(last_trimmed, L"goto :eof"))) {
            swprintf(fail_reason, fail_reason_count,
                     L"Label \"%ls\" is unreachable (previous block always exits before falling through).", cur->label);
            free(blocks);
            return false;
        }

        prev->end = cur->end;
        cur->merged_into_prev = true;
        cur->is_function_scope = (prev->kind == BLOCK_FUNCTION) || prev->is_function_scope;
    }

    *out_blocks = blocks;
    *out_block_count = block_count;
    return true;
}

/* Converts one already-classified statement line (no labels/goto/call — those
   are handled structurally by the caller). Returns false + fail_reason on an
   unrecognized statement. */
/* Strips a trailing ">nul", ">nul 2>&1", or "2>&1" redirection from a
   trimmed command segment (PowerShell doesn't need it for these idioms). */
static void bat_strip_redirection(wchar_t *line) {
    wchar_t *hit = StrStrIW(line, L">nul 2>&1");
    if (!hit) hit = StrStrIW(line, L"2>&1");
    if (!hit) hit = StrStrIW(line, L">nul");
    if (hit) {
        while (hit > line && (hit[-1] == L' ' || hit[-1] == L'\t')) hit--;
        *hit = L'\0';
    }
}

/* Converts a single non-piped command segment (no leading/trailing pipe) to
   its PowerShell equivalent expression, e.g. "sc query %1" -> "& sc.exe query $1".
   Returns false with fail_reason set if the segment isn't recognized. */
static bool bat_convert_pipe_segment(const wchar_t *raw_segment, wchar_t *dst, size_t dst_count,
                                     bool in_function_scope, wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t seg[1024];
    wchar_t value_rw[1024];
    bat_trim_copy(seg, ARRAY_COUNT(seg), raw_segment);
    bat_strip_redirection(seg);
    bat_trim_copy(seg, ARRAY_COUNT(seg), seg);

    if (bat_starts_with_i(seg, L"sc stop ") || bat_starts_with_i(seg, L"sc query ") || bat_starts_with_i(seg, L"sc start ")) {
        bat_rewrite_vars(seg + 3, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        swprintf(dst, dst_count, L"& sc.exe %ls", value_rw);
        return true;
    }
    if (bat_starts_with_i(seg, L"findstr ")) {
        /* Kept as the real findstr.exe (not Select-String): this pipe chain
           is typically consumed by a following "if errorlevel" check, and
           $LASTEXITCODE only reflects the last NATIVE executable run — a
           PowerShell cmdlet like Select-String would leave it stale. */
        bat_rewrite_vars(seg + 8, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        swprintf(dst, dst_count, L"findstr.exe %ls", value_rw);
        return true;
    }

    if (fail_reason) {
        swprintf(fail_reason, fail_reason_count, L"Unsupported command in pipe: \"%ls\"", seg);
    }
    return false;
}

/* Splits a line on top-level '|' characters (there is no quoting to worry
   about in the recognized idioms) and converts each segment, joining them
   into a single PowerShell pipeline expression. */
static bool bat_convert_pipeline(const wchar_t *line, wchar_t *dst, size_t dst_count, bool in_function_scope,
                                  wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t work[1024];
    wchar_t *segment;
    wchar_t *next_token = NULL;
    wchar_t joined[1024] = L"";
    bool first = true;
    wcscpy_s(work, ARRAY_COUNT(work), line);
    segment = wcstok_s(work, L"|", &next_token);
    while (segment) {
        wchar_t converted[512];
        if (!bat_convert_pipe_segment(segment, converted, ARRAY_COUNT(converted), in_function_scope, fail_reason, fail_reason_count)) {
            return false;
        }
        if (!first) wcscat_s(joined, ARRAY_COUNT(joined), L" | ");
        if (!first) wcscat_s(joined, ARRAY_COUNT(joined), L"(");
        wcscat_s(joined, ARRAY_COUNT(joined), converted);
        if (!first) wcscat_s(joined, ARRAY_COUNT(joined), L")");
        first = false;
        segment = wcstok_s(NULL, L"|", &next_token);
    }
    swprintf(dst, dst_count, L"%ls", joined);
    return true;
}

static bool convert_batch_stmt(const wchar_t *raw_line, bool in_function_scope, PsLineBuf *out,
                                wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t line[1024];
    wchar_t value_rw[1024];
    bat_trim_copy(line, ARRAY_COUNT(line), raw_line);

    if (bat_is_blank_or_comment(line)) return true;
    if (bat_starts_with_i(line, L"@echo off") || bat_starts_with_i(line, L"echo off")) return true;

    if (wcschr(line, L'|') != NULL) {
        wchar_t piped[1024];
        if (!bat_convert_pipeline(line, piped, ARRAY_COUNT(piped), in_function_scope, fail_reason, fail_reason_count)) return false;
        return ps_buf_push(out, piped);
    }

    if (bat_starts_with_i(line, L"set ")) {
        const wchar_t *rest = bat_skip_ws(line + 4);
        const wchar_t *eq = wcschr(rest, L'=');
        if (eq) {
            wchar_t name[256], value[768];
            size_t name_len = (size_t)(eq - rest);
            if (name_len >= ARRAY_COUNT(name)) name_len = ARRAY_COUNT(name) - 1;
            wcsncpy_s(name, ARRAY_COUNT(name), rest, name_len);
            wcscpy_s(value, ARRAY_COUNT(value), eq + 1);
            bat_rewrite_vars(value, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
            return ps_buf_pushf(out, L"$%ls = '%ls'", name, value_rw);
        }
    }

    if (bat_starts_with_i(line, L"echo.")) return ps_buf_push(out, L"Write-Host ''");
    if (bat_starts_with_i(line, L"echo ")) {
        bat_rewrite_vars(line + 5, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        return ps_buf_pushf(out, L"Write-Host \"%ls\"", value_rw);
    }

    if (wcscmp(line, L"pause") == 0) return ps_buf_push(out, L"Read-Host 'Press Enter to close'");

    if (bat_starts_with_i(line, L"timeout /t ")) {
        int seconds = _wtoi(bat_skip_ws(line + 11));
        return ps_buf_pushf(out, L"Start-Sleep -Seconds %d", seconds);
    }

    if (bat_starts_with_i(line, L"sc stop ") || bat_starts_with_i(line, L"sc query ") || bat_starts_with_i(line, L"sc start ")) {
        bat_rewrite_vars(line + 3, value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        return ps_buf_pushf(out, L"& sc.exe %ls", value_rw);
    }

    if (bat_starts_with_i(line, L"taskkill ") || bat_starts_with_i(line, L"taskkill.exe ")) {
        const wchar_t *rest = wcschr(line, L' ');
        bat_rewrite_vars(rest ? rest + 1 : L"", value_rw, ARRAY_COUNT(value_rw), in_function_scope);
        return ps_buf_pushf(out, L"& taskkill.exe %ls", value_rw);
    }

    if (fail_reason) {
        swprintf(fail_reason, fail_reason_count, L"Unsupported batch statement: \"%ls\"", line);
    }
    return false;
}

/*
 * Recognizes exactly the fixed idiom:
 *   net session >nul 2>&1
 *   if %errorlevel% neq 0 (
 *       ...
 *       powershell -Command "Start-Process '%~f0' -Verb RunAs"
 *       exit /b
 *   )
 * emitted as a single PowerShell elevation guard. Returns the number of
 * source lines consumed (0 if the lines at *i do not match this idiom).
 */
static int bat_try_admin_elevation_idiom(const wchar_t **lines, int count, int i, PsLineBuf *out) {
    wchar_t l0[1024], l1[1024];
    int j;
    bool saw_start_process = false;
    int consumed;
    if (i >= count) return 0;
    bat_trim_copy(l0, ARRAY_COUNT(l0), lines[i]);
    if (!bat_starts_with_i(l0, L"net session")) return 0;
    if (i + 1 >= count) return 0;
    bat_trim_copy(l1, ARRAY_COUNT(l1), lines[i + 1]);
    if (!(bat_starts_with_i(l1, L"if %errorlevel% neq 0") || bat_starts_with_i(l1, L"if not %errorlevel% == 0"))) return 0;
    if (wcschr(l1, L'(') == NULL) return 0;

    for (j = i + 2; j < count; ++j) {
        wchar_t lt[1024];
        bat_trim_copy(lt, ARRAY_COUNT(lt), lines[j]);
        if (wcscmp(lt, L")") == 0) { j++; break; }
        if (bat_starts_with_i(lt, L"powershell") && StrStrIW(lt, L"start-process")) saw_start_process = true;
    }
    if (!saw_start_process) return 0;
    consumed = j - i;

    ps_buf_push(out, L"if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {");
    ps_buf_push(out, L"  Write-Host 'Requesting administrative privileges...'");
    ps_buf_push(out, L"  Start-Process -FilePath (Get-Process -Id $PID).Path -Verb RunAs");
    ps_buf_push(out, L"  return");
    ps_buf_push(out, L"}");
    return consumed;
}

/* Emits the statements in lines[start:end), skipping labels/goto/call (the
   caller already accounted for those structurally) and the admin-elevation
   idiom (handled specially). Returns false with fail_reason set on the
   first unrecognized statement. */
/*
 * Handles a multi-line "if errorlevel 1 ( <body...> )" block whose body
 * contains (or is) a "goto <self_label>" — the batch retry-loop idiom.
 * The goto is replaced with "continue <self_label>"; every other line in
 * the body is converted normally and the whole thing is wrapped in
 * "if ($LASTEXITCODE -ne 0) { ... }". Returns the number of source lines
 * consumed (0 if lines[i] does not open such a block).
 */
static int bat_try_errorlevel_if_block(const wchar_t **lines, int count, int i, const wchar_t *self_label,
                                        bool in_function_scope, PsLineBuf *out, wchar_t *fail_reason, size_t fail_reason_count) {
    wchar_t head[1024];
    int j, close_line;
    bat_trim_copy(head, ARRAY_COUNT(head), lines[i]);
    if (!bat_starts_with_i(head, L"if errorlevel 1 (") && !bat_starts_with_i(head, L"if errorlevel 1(")) return 0;

    close_line = -1;
    for (j = i + 1; j < count; ++j) {
        wchar_t t[1024];
        bat_trim_copy(t, ARRAY_COUNT(t), lines[j]);
        if (wcscmp(t, L")") == 0) { close_line = j; break; }
    }
    if (close_line < 0) return 0;

    if (!ps_buf_push(out, L"if ($LASTEXITCODE -ne 0) {")) return -1;
    for (j = i + 1; j < close_line; ++j) {
        wchar_t t[1024];
        bat_trim_copy(t, ARRAY_COUNT(t), lines[j]);
        if (bat_is_blank_or_comment(t)) continue;
        if (self_label && bat_line_is_goto_to(t, self_label)) {
            if (!ps_buf_pushf(out, L"  continue %ls", self_label)) return -1;
            continue;
        }
        {
            PsLineBuf inner = {0};
            if (!convert_batch_stmt(lines[j], in_function_scope, &inner, fail_reason, fail_reason_count)) {
                ps_buf_free(&inner);
                return -1;
            }
            {
                int k;
                for (k = 0; k < inner.count; ++k) {
                    if (!ps_buf_pushf(out, L"  %ls", inner.lines[k])) { ps_buf_free(&inner); return -1; }
                }
            }
            ps_buf_free(&inner);
        }
    }
    if (!ps_buf_push(out, L"}")) return -1;
    return close_line - i + 1;
}

/* Finds the merged-in loop block (if any) whose label line is exactly
   src_line_index, so a mid-body label can be expanded into its own
   ":Label while ($true) { ... }" wrapper instead of being skipped. */
static BatBlock *bat_find_merged_loop_at_label(BatBlock *blocks, int block_count, int label_line_index) {
    int i;
    for (i = 0; i < block_count; ++i) {
        if (blocks[i].merged_into_prev && blocks[i].start - 1 == label_line_index) return &blocks[i];
    }
    return NULL;
}

static bool convert_block_body(const wchar_t **lines, int count, int start, int end, const wchar_t *self_label,
                                int self_goto_line, bool in_function_scope, BatBlock *all_blocks, int all_block_count,
                                PsLineBuf *out, wchar_t *fail_reason, size_t fail_reason_count) {
    int i = start;
    (void)self_goto_line;
    while (i < end) {
        wchar_t trimmed[1024];
        bat_trim_copy(trimmed, ARRAY_COUNT(trimmed), lines[i]);

        if (bat_is_blank_or_comment(trimmed)) { i++; continue; }
        if (trimmed[0] == L':' ) {
            BatBlock *nested = bat_find_merged_loop_at_label(all_blocks, all_block_count, i);
            if (nested) {
                if (!ps_buf_pushf(out, L":%ls while ($true) {", nested->label)) return false;
                {
                    PsLineBuf body = {0};
                    int k;
                    if (!convert_block_body(lines, count, nested->start, nested->end, nested->label, nested->self_goto_line,
                                             in_function_scope, all_blocks, all_block_count, &body, fail_reason, fail_reason_count)) {
                        ps_buf_free(&body);
                        return false;
                    }
                    for (k = 0; k < body.count; ++k) {
                        if (!ps_buf_pushf(out, L"  %ls", body.lines[k])) { ps_buf_free(&body); return false; }
                    }
                    ps_buf_free(&body);
                }
                if (!ps_buf_push(out, L"  break")) return false;
                if (!ps_buf_push(out, L"}")) return false;
                i = nested->end;
                continue;
            }
            i++;
            continue;               /* a label with no merged block — shouldn't occur */
        }
        if (self_label && bat_line_is_goto_to(trimmed, self_label)) {
            if (!ps_buf_pushf(out, L"continue %ls", self_label)) return false;
            i++;
            continue;
        }
        if (bat_starts_with_i(trimmed, L"if errorlevel 1 goto ")) {
            wchar_t target[256];
            bat_extract_label_name(trimmed + 21, target, ARRAY_COUNT(target));
            if (self_label && _wcsicmp(target, self_label) == 0) {
                if (!ps_buf_pushf(out, L"if ($LASTEXITCODE -ne 0) { continue %ls }", self_label)) return false;
                i++;
                continue;
            }
            if (fail_reason) {
                swprintf(fail_reason, fail_reason_count, L"Unsupported 'if errorlevel 1 goto %ls': target is not this block's own label.", target);
            }
            return false;
        }

        {
            int consumed = (int)bat_try_errorlevel_if_block(lines, count, i, self_label, in_function_scope, out, fail_reason, fail_reason_count);
            if (consumed < 0) return false;
            if (consumed > 0) { i += consumed; continue; }
        }

        {
            int consumed = bat_try_admin_elevation_idiom(lines, count, i, out);
            if (consumed > 0) { i += consumed; continue; }
        }

        if (bat_starts_with_i(trimmed, L"call :")) {
            wchar_t target[256];
            bat_extract_call_label(trimmed + 6, target, ARRAY_COUNT(target));
            /* forward remaining args on the call line, e.g. "call :Fn %1" —
               args are rewritten in the CALLER's scope, not the callee's. */
            {
                const wchar_t *after = trimmed + 6 + wcslen(target);
                wchar_t args_rw[512] = L"";
                const wchar_t *args_start = bat_skip_ws(after);
                if (*args_start) bat_rewrite_vars(args_start, args_rw, ARRAY_COUNT(args_rw), in_function_scope);
                if (!ps_buf_pushf(out, L"%ls %ls", target, args_rw)) return false;
            }
            i++;
            continue;
        }

        if (bat_starts_with_i(trimmed, L"exit /b")) {
            if (!ps_buf_push(out, L"return")) return false;
            i++;
            continue;
        }
        if (bat_starts_with_i(trimmed, L"goto :eof")) {
            if (!ps_buf_push(out, L"return")) return false;
            i++;
            continue;
        }

        if (!convert_batch_stmt(lines[i], in_function_scope, out, fail_reason, fail_reason_count)) return false;
        i++;
    }
    return true;
}

bool convert_batch_to_powershell(const wchar_t **src_lines, int src_count,
                                  wchar_t ***out_lines, int *out_count,
                                  BatchConversionErrorReporter report_error) {
    PsLineBuf buf = {0};
    BatBlock *blocks = NULL;
    int block_count = 0;
    int b;
    wchar_t fail_reason[512] = {0};

    if (!out_lines || !out_count || src_count < 0 || (src_count > 0 && !src_lines)) {
        if (report_error) report_error(L"LaunchBox - Batch Conversion Failed",
                                         L"Invalid batch conversion input.");
        return false;
    }
    *out_lines = NULL;
    *out_count = 0;

    if (!bat_segment_blocks(src_lines, src_count, &blocks, &block_count, fail_reason, ARRAY_COUNT(fail_reason))) {
        if (report_error) report_error(L"LaunchBox — Batch Conversion Failed", fail_reason[0] ? fail_reason : L"Could not analyze label structure.");
        return false;
    }

    for (b = 0; b < block_count; ++b) {
        BatBlock *blk = &blocks[b];
        if (blk->merged_into_prev) continue; /* emitted inline by the parent block via convert_block_body() */
        if (blk->kind == BLOCK_TOPLEVEL) {
            if (!convert_block_body(src_lines, src_count, blk->start, blk->end, NULL, -1, false, blocks, block_count,
                                     &buf, fail_reason, ARRAY_COUNT(fail_reason))) {
                goto fail;
            }
        } else if (blk->kind == BLOCK_FUNCTION) {
            if (!ps_buf_pushf(&buf, L"function %ls {", blk->label)) goto alloc_fail;
            if (!ps_buf_push(&buf, L"  param($p1, $p2, $p3, $p4, $p5, $p6, $p7, $p8, $p9)")) goto alloc_fail;
            {
                PsLineBuf body = {0};
                int k;
                if (!convert_block_body(src_lines, src_count, blk->start, blk->end, blk->label, blk->self_goto_line,
                                         true, blocks, block_count, &body, fail_reason, ARRAY_COUNT(fail_reason))) {
                    ps_buf_free(&body);
                    goto fail;
                }
                for (k = 0; k < body.count; ++k) {
                    if (!ps_buf_pushf(&buf, L"  %ls", body.lines[k])) { ps_buf_free(&body); goto alloc_fail; }
                }
                ps_buf_free(&body);
            }
            if (!ps_buf_push(&buf, L"}")) goto alloc_fail;
        } else { /* BLOCK_LOOP, not merged into a parent — a standalone retry loop */
            if (!ps_buf_pushf(&buf, L":%ls while ($true) {", blk->label)) goto alloc_fail;
            {
                PsLineBuf body = {0};
                int k;
                if (!convert_block_body(src_lines, src_count, blk->start, blk->end, blk->label, blk->self_goto_line,
                                         blk->is_function_scope, blocks, block_count, &body, fail_reason, ARRAY_COUNT(fail_reason))) {
                    ps_buf_free(&body);
                    goto fail;
                }
                for (k = 0; k < body.count; ++k) {
                    if (!ps_buf_pushf(&buf, L"  %ls", body.lines[k])) { ps_buf_free(&body); goto alloc_fail; }
                }
                ps_buf_free(&body);
            }
            /* convert_block_body() already places "continue <label>" inside
               the translated "if ($LASTEXITCODE -ne 0) { ... }" guard; batch
               semantics are "if the condition is false, fall through and stop
               looping", so the loop's natural end is an unconditional break. */
            if (!ps_buf_push(&buf, L"  break")) goto alloc_fail;
            if (!ps_buf_push(&buf, L"}")) goto alloc_fail;
        }
    }

    free(blocks);
    *out_lines = buf.lines;
    *out_count = buf.count;
    return true;

alloc_fail:
    if (report_error) report_error(L"LaunchBox Error", L"Out of memory while converting batch file.");
fail:
    ps_buf_free(&buf);
    free(blocks);
    if (fail_reason[0]) {
        if (report_error) report_error(L"LaunchBox — Batch Conversion Failed", fail_reason);
    }
    return false;
}


