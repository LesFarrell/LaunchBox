#ifndef LAUNCHER_PROCESS_CONTROL_H
#define LAUNCHER_PROCESS_CONTROL_H

#include <stdbool.h>

#include "../entry.h"

/* Stops every process matching the entry command. */
bool process_control_stop_entry(const Entry *entry);

#endif
