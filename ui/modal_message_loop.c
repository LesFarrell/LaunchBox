#include "modal_message_loop.h"

int modal_message_get(MSG *message) {
    int result = GetMessageW(message, NULL, 0, 0);
    if (result == 0) PostQuitMessage((int)message->wParam);
    return result;
}
