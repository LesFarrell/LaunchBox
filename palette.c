#include "palette.h"

void palette_init(Palette *palette) {
    if (!palette) return;
    palette->application_background = RGB(0x1A, 0x1D, 0x23);
    palette->card_background = RGB(0x25, 0x28, 0x30);
    palette->card_hover_background = RGB(0x1E, 0x3A, 0x5F);
    palette->primary_accent = RGB(0x3B, 0x82, 0xF6);
    palette->hover_accent = RGB(0x60, 0xA5, 0xFA);
    palette->admin_badge_background = RGB(0x4A, 0x1F, 0x24);
    palette->admin_badge_text = RGB(0xB9, 0x9A, 0x55);
    palette->admin_badge_border = RGB(0x63, 0x2C, 0x32);
    palette->primary_text = RGB(0xE5, 0xE7, 0xEB);
    palette->muted_text = RGB(0x6B, 0x72, 0x80);
    palette->monospace_text = RGB(0x86, 0xEF, 0xAC);
    palette->interface_border = RGB(0x37, 0x40, 0x4E);
    palette->success_text = RGB(0x4A, 0xDE, 0x80);
    palette->failure_text = RGB(0xF8, 0x71, 0x71);
    palette->graph_primary_line = RGB(0x60, 0xA5, 0xFA);
    palette->graph_secondary_line = RGB(0x86, 0xEF, 0xAC);
}
