#ifndef LAUNCHER_MODAL_MESSAGE_LOOP_H
#define LAUNCHER_MODAL_MESSAGE_LOOP_H

#include <windows.h>

/* Preserves WM_QUIT while a nested modal window pumps messages. */
int modal_message_get(MSG *message);

#endif
