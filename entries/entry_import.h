#ifndef LAUNCHER_ENTRIES_ENTRY_IMPORT_H
#define LAUNCHER_ENTRIES_ENTRY_IMPORT_H

#include "../batch_convert.h"
#include "../entry.h"

typedef struct {
    const EntryList *existing_entries;
    const wchar_t *scripts_directory;
    BatchConversionErrorReporter report_error;
} EntryImportContext;

typedef enum {
    ENTRY_IMPORT_OK,
    ENTRY_IMPORT_UPDATED,
    ENTRY_IMPORT_UNSUPPORTED,
    ENTRY_IMPORT_DUPLICATE,
    ENTRY_IMPORT_FAILED
} EntryImportResult;

EntryImportResult entry_import_build(const EntryImportContext *context,
                                     const wchar_t *source_path,
                                     Entry *out_entry);

#endif
