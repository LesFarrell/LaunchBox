#!/usr/bin/env python3
"""32-bit bit manipulator.

The original Windows program showed two 32-bit long integers as 32 LEDs (four
groups of eight bits).  Bits can be toggled by clicking the LEDs, values can be
entered in decimal or hexadecimal, and AND / OR / XOR (plus the NOT, SHL and SHR
helpers) are shown both as LEDs and as decimal/hexadecimal results.

This is a self-contained, single-file tkinter program.
"""

from functools import partial
import os
import tkinter as tk
import tkinter.font as tkfont

# ---------------------------------------------------------------------------
# Embedded artwork (LEDs, window icon, and radio-button bitmaps)
# ---------------------------------------------------------------------------

ASSETS_B64 = {
    'bit0': (
        'iVBORw0KGgoAAAANSUhEUgAAAAoAAAASCAIAAADt1dgcAAAAR0lEQVR42u2Suw3AMBBCny1vdDsx1O3ETmmcJv5Idh0qpCdo'
        'oEhirQYoEzDxYVbU7gaWuKdNGE/LK1v9+Aa3d5LjdABlf4cHX38MjpshC+sAAAAASUVORK5CYII='
    ),
    'bit1': (
        'iVBORw0KGgoAAAANSUhEUgAAAAoAAAASCAIAAADt1dgcAAAAVklEQVR42t2SwQ2AMAwDrxEbZacwE93JO/EBSiFkAPyLTueH'
        'lRYRfGcBtugAmkln9bDj0NPTZaMEj/J74YgDWM7OWMFm+x/YC+yvUeVFeTaZ5ECr32EHy6wPkR6XRz8AAAAASUVORK5CYII='
    ),
    'main_icon': (
        'iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAAZUlEQVR42sWSUQrAMAhDk568Pbn7sWPYWZUOlh8bYgUfEoDg'
        'QA3djJi+G+/khGhMbRB9P+smb3fgidEKVkOnD+eHyfkdxCS0d4gFaCvEIrR1hSK0HyE6Pgdx42OIgY8hJi79COIF7ms6E1KD'
        'idwAAAAASUVORK5CYII='
    ),
    'radio_on': (
        'iVBORw0KGgoAAAANSUhEUgAAAAwAAAAMCAIAAADZF8uwAAAAlUlEQVR42o1QuRHEIAwUHsogUBeElEIMJVAIMaVYIV0wA31w'
        'gYwMjm6j/Xgkdd83LLTWhCOicL3HtVY4wVXNDY5zzhLHGAHAe09EWty9wXKM8YhSSghhLrApsvc+57z200qpD2Fc8AeO0v7c'
        'UUJEay3PIr9hPsYwxhDRc1NK6Z1lNY5lIqIx5hOwQ0Tvxlk456TEDuMH7dhcdebnepkAAAAASUVORK5CYII='
    ),
    'radio_off': (
        'iVBORw0KGgoAAAANSUhEUgAAAAwAAAAMCAIAAADZF8uwAAAAi0lEQVR42q2Quw3EIAyGnRNjuPAWlIxCDSMwCDWj4JItkPAe'
        'pHBCHtJJV9xX+X/Ikr3VWuGk975mIlqzucetNXiiVaMNjXPOK44xAoD3npnNcu8NlSJyiFJKCGF+YYwx5/zAD/yxRETWWr3l'
        'hYggIjMfm1JK1y1n4/FMIkLEV6AOM18fV+GcWyV1lB15pFZ1IRgQLwAAAABJRU5ErkJggg=='
    ),
}

# ---------------------------------------------------------------------------
# Colours and geometry
# ---------------------------------------------------------------------------

BG = "#C0C0C0"          # clSilver form background
FACE = "#F0F0F0"        # clBtnFace on the original system
WHITE = "#FFFFFF"
LIGHT = "#E3E3E3"
SHADOW = "#A0A0A0"
DKSHADOW = "#696969"

TEAL = "#008080"        # clTeal
NAVY = "#000080"        # clNavy
RED = "#FF0000"         # clRed
HIGHLIGHT = "#0078D4"   # default Windows edit selection background
BLACK = "#000000"

CLIENT_W = 584
CLIENT_H = 290
MASK32 = 0xFFFFFFFF
HEX_DIGITS = "0123456789ABCDEF"

# four LED groups, left to right: (left, bit offset of the group's lowest bit)
BIT_GROUPS = ((92, 24), (176, 16), (260, 8), (344, 0))

ROW_TOPS = {1: 32, 2: 152, 3: 248}      # LEDs
ROW_LABEL_TOPS = {1: 52, 2: 172, 3: 268}
ROW_NAME_TOPS = {1: 7, 2: 127, 3: 223}
ROW_CTRL_TOPS = {1: 14, 2: 134, 3: 230}

# name -> (left, top, width, height, hint)
BUTTON_RECTS = {
    "Clear1": (12, 31, 37, 20, "Clears the expression"),
    "Shl1": (56, 11, 29, 20, "Shifts the integer value left one bit"),
    "Shr1": (56, 31, 29, 20, "Shifts the integer value right one bit"),
    "Not1": (56, 51, 29, 20, "Negates the integer value"),
    "Clear2": (12, 151, 37, 20, "Clears the expression"),
    "Shl2": (56, 131, 29, 20, "Shifts the integer value left one bit"),
    "Shr2": (56, 151, 29, 20, "Shifts the integer value right one bit"),
    "Not2": (56, 171, 29, 20, "Negates the integer value"),
}

# key -> (left, top, width, height, caption, hint)
RADIO_RECTS = {
    "AND": (252, 93, 45, 17, "AND",
            "Performs a logical AND of value 1 with value 2"),
    "OR": (299, 93, 45, 17, "OR",
           "Performs a logical OR of value 1 with value 2"),
    "XOR": (344, 93, 45, 17, "XOR",
            "Performs a logical XOR of value 1 with value 2"),
}

# DFM positions of the six edit controls (left, top, width, height)
EDIT_RECTS = {
    "dec1": (430, 31, 73, 20),
    "hex1": (508, 31, 65, 20),
    "dec2": (430, 151, 73, 20),
    "hex2": (508, 151, 65, 20),
    "resdec": (430, 247, 73, 20),
    "reshex": (508, 247, 65, 20),
}


# ---------------------------------------------------------------------------
# Drawing helpers
# ---------------------------------------------------------------------------

def draw_line(c, x0, y0, x1, y1, color, tags=()):
    # Tk canvas lines do not paint the final endpoint pixel; extend the line
    # by one pixel along its non-zero axis so 1px bevels cover both corners.
    if y0 == y1 and x1 >= x0:
        x1 += 1
    elif x0 == x1 and y1 >= y0:
        y1 += 1
    c.create_line(x0, y0, x1, y1, fill=color, width=1, tags=tags)


def draw_bevel(c, x, y, w, h, *, raised=True):
    top_left, bottom_right = (WHITE, SHADOW) if raised else (SHADOW, WHITE)
    draw_line(c, x, y, x + w - 2, y, top_left)
    draw_line(c, x, y, x, y + h - 1, top_left)
    draw_line(c, x + w - 1, y, x + w - 1, y + h - 1, bottom_right)
    draw_line(c, x + 1, y + h - 1, x + w - 1, y + h - 1, bottom_right)


def edit_border(c, x, y, w, h):
    """The two-pixel sunken border around an original VCL TEdit."""
    # outer: shadow top/left, white bottom/right
    draw_line(c, x, y, x + w - 2, y, SHADOW)
    draw_line(c, x, y, x, y + h - 2, SHADOW)
    draw_line(c, x + w - 1, y, x + w - 1, y + h - 1, WHITE)
    draw_line(c, x, y + h - 1, x + w - 1, y + h - 1, WHITE)
    # inner: dark shadow top/left, light bottom/right
    draw_line(c, x + 1, y + 1, x + w - 3, y + 1, DKSHADOW)
    draw_line(c, x + 1, y + 1, x + 1, y + h - 3, DKSHADOW)
    draw_line(c, x + w - 2, y + 1, x + w - 2, y + h - 2, LIGHT)
    draw_line(c, x + 1, y + h - 2, x + w - 2, y + h - 2, LIGHT)


def button_face(c, x, y, w, h, pressed=False, tags=()):
    """Draw the classic 2-pixel VCL/Windows button bevel and face."""
    if not pressed:
        # outer bevel: white top/left, dark shadow bottom/right
        draw_line(c, x, y, x + w - 2, y, WHITE, tags)
        draw_line(c, x, y, x, y + h - 2, WHITE, tags)
        draw_line(c, x + w - 1, y, x + w - 1, y + h - 1, DKSHADOW, tags)
        draw_line(c, x, y + h - 1, x + w - 1, y + h - 1, DKSHADOW, tags)
        # inner bevel: light top/left, shadow bottom/right
        draw_line(c, x + 1, y + 1, x + w - 3, y + 1, LIGHT, tags)
        draw_line(c, x + 1, y + 1, x + 1, y + h - 3, LIGHT, tags)
        draw_line(c, x + w - 2, y + 1, x + w - 2, y + h - 2, SHADOW, tags)
        draw_line(c, x + 1, y + h - 2, x + w - 2, y + h - 2, SHADOW, tags)
    else:
        # pushed in: reverse the bevels
        draw_line(c, x, y, x + w - 2, y, DKSHADOW, tags)
        draw_line(c, x, y, x, y + h - 2, DKSHADOW, tags)
        draw_line(c, x + w - 1, y, x + w - 1, y + h - 1, WHITE, tags)
        draw_line(c, x, y + h - 1, x + w - 1, y + h - 1, WHITE, tags)
        draw_line(c, x + 1, y + 1, x + w - 3, y + 1, SHADOW, tags)
        draw_line(c, x + 1, y + 1, x + 1, y + h - 3, SHADOW, tags)
        draw_line(c, x + w - 2, y + 1, x + w - 2, y + h - 2, LIGHT, tags)
        draw_line(c, x + 1, y + h - 2, x + w - 2, y + h - 2, LIGHT, tags)
    if tags:
        c.create_rectangle(x + 2, y + 2, x + w - 3, y + h - 3,
                           fill=FACE, outline=FACE, tags=tags)
    else:
        c.create_rectangle(x + 2, y + 2, x + w - 3, y + h - 3,
                           fill=FACE, outline=FACE)


def hit_control(rects, x, y):
    for key, (left, top, width, height, *_) in rects.items():
        if left <= x < left + width and top <= y < top + height:
            return key
    return None


def hit_led(x, y):
    for row, top in ROW_TOPS.items():
        if top <= y < top + 18:
            for left, offset in BIT_GROUPS:
                if left <= x < left + 80:
                    # Preserve the original right-edge wrap and x86 shift mask.
                    index = (x - left + 1) // 10
                    return row, (7 - index + offset) & 31
    return None


def to_signed(value):
    value &= MASK32
    return value - 0x100000000 if value & 0x80000000 else value


def to_hex(value):
    return "%08X" % (value & MASK32)


def apply_fixed_titlebar(win):
    """Remove minimize/maximize boxes so the title bar matches bsSingle +
    BorderIcons=[biSystemMenu] (the window keeps a system menu and Close)."""
    if os.name != "nt":
        return
    try:
        import ctypes
        win.update_idletasks()
        user32 = ctypes.windll.user32
        hwnd = user32.GetParent(win.winfo_id()) or win.winfo_id()
        gwl_style = -16
        style = user32.GetWindowLongW(hwnd, gwl_style)
        new_style = style & ~(0x00010000 | 0x00020000 | 0x00040000)
        if new_style != style:
            user32.SetWindowLongW(hwnd, gwl_style, new_style)
            user32.SetWindowPos(hwnd, 0, 0, 0, 0, 0,
                                0x0001 | 0x0002 | 0x0004 | 0x0020 | 0x0040)
    except Exception:
        pass


# ---------------------------------------------------------------------------
# Parsing rules (matching the original KeyPress handlers)
# ---------------------------------------------------------------------------

def parse_decimal(text):
    """Reproduce the original EditInt KeyPress Enter handler.

    An empty edit becomes "0"; a leading '-' is kept; all other characters
    except ASCII digits are discarded.  StrToInt is then used, with any
    conversion/overflow error producing 0.  (The old StrToInt also rejects
    -2147483648, even though IntToStr can display it.)"""
    if text == "":
        text = "0"
    sign = "-" if text.startswith("-") else ""
    digits = "".join(ch for ch in text if "0" <= ch <= "9")
    candidate = sign + digits
    try:
        if candidate in ("", "-", "+"):
            raise ValueError
        number = int(candidate, 10)
        if number < -2147483647 or number > 2147483647:
            raise ValueError
    except ValueError:
        number = 0
    return number & MASK32


def parse_hex(text):
    """Reproduce the original EditHex KeyPress Enter handler.

    Only characters in '0123456789ABCDEF' survive; the remaining text is read
    as a base-16 number, wrapping modulo 2**32."""
    kept = "".join(ch for ch in text if ch in HEX_DIGITS)
    value = 0
    last = len(kept) - 1
    for i, ch in enumerate(kept):
        value = (value + HEX_DIGITS.index(ch)) & MASK32
        if i < last:
            value = (value << 4) & MASK32
    return value


# ---------------------------------------------------------------------------
# Main application
# ---------------------------------------------------------------------------

class BitwiseApp:
    def __init__(self, root):
        self.root = root
        self.root.title("Bit Calculator")
        self.root.configure(bg=BG)
        self.root.resizable(False, False)
        self.root.geometry("%dx%d+279+260" % (CLIENT_W, CLIENT_H))
        self.root.protocol("WM_DELETE_WINDOW", self.close)

        self.images = {
            name: tk.PhotoImage(master=self.root, data=data)
            for name, data in ASSETS_B64.items()
        }
        self.root.iconphoto(True, self.images["main_icon"])

        self.font_normal = tkfont.Font(root=self.root, family="MS Sans Serif",
                                       size=-11, weight="normal")
        self.font_bold = tkfont.Font(root=self.root, family="MS Sans Serif",
                                     size=-11, weight="bold")
        self.font_small = tkfont.Font(root=self.root, family="Small Fonts",
                                      size=-9, weight="normal")

        # 32-bit values are kept unsigned internally (0..0xFFFFFFFF).
        self.value1 = 0
        self.value2 = 0
        self.result = 0
        self.radio = "AND"

        self.pressed = None          # ('button'|'radio', key)
        self._hover_text = None
        self._hint_after = None
        self._hint_window = None

        self.bit_items = {}
        self.radio_items = {}
        self.entries = {}

        self.canvas = tk.Canvas(self.root, width=CLIENT_W, height=CLIENT_H,
                                bg=BG, bd=0, highlightthickness=0)
        self.canvas.place(x=0, y=0, width=CLIENT_W, height=CLIENT_H)

        self._draw_static()
        self._create_entries()
        self._bind_events()
        self.update_display(0)

        self.root.update_idletasks()
        apply_fixed_titlebar(self.root)
        self.root.after_idle(self._startup_focus)

    # ----- startup / close -------------------------------------------------

    def _startup_focus(self):
        try:
            self.entries["dec1"].focus_set()
        except tk.TclError:
            pass

    def close(self):
        self._cancel_hint()
        try:
            self.root.destroy()
        except tk.TclError:
            pass

    # ----- static canvas drawing ------------------------------------------

    def _draw_static(self):
        c = self.canvas

        # Large raised group boxes (Bevel17, Bevel18, Bevel20, Bevel30)
        draw_bevel(c, 4, 4, 577, 74)
        draw_bevel(c, 4, 124, 577, 74)
        draw_bevel(c, 176, 88, 217, 26)
        draw_bevel(c, 84, 220, 497, 65)

        # Vertical raised separators (Bevel19, Bevel21, Bevel31): left edge
        # highlight with a one-pixel shadow to its right.
        for top, height in ((78, 10), (114, 10), (198, 22)):
            draw_line(c, 288, top, 288, top + height - 1, WHITE)
            draw_line(c, 289, top, 289, top + height - 1, SHADOW)

        # LED group bevels and LEDs
        for row in (1, 2, 3):
            top = ROW_TOPS[row]
            for left, offset in BIT_GROUPS:
                draw_bevel(c, left - 1, top - 1, 82, 20, raised=False)
                for local_bit in range(8):
                    bit = offset + local_bit
                    x = left + (7 - local_bit) * 10
                    item = c.create_image(x, top, anchor="nw",
                                          image=self.images["bit0"])
                    self.bit_items[(row, bit)] = item

        # Under-LED bit-number baseline segments (Bevel5..8 etc.): each is a
        # two-pixel lowered line, shadow above a white highlight.
        for row in (1, 2, 3):
            y = ROW_LABEL_TOPS[row] + 5
            for x, width in ((104, 55), (189, 55), (272, 58), (353, 61)):
                draw_line(c, x, y, x + width - 1, y, SHADOW)
                draw_line(c, x, y + 1, x + width - 1, y + 1, WHITE)

        # Small bit numbers below each LED group
        small = self.font_small
        for row in (1, 2, 3):
            top = ROW_LABEL_TOPS[row]
            labels = ((92, "31"), (161, "24"), (176, "23"), (245, "16"),
                      (259, "15"), (332, "8"), (345, "7"), (416, "0"))
            for x, text in labels:
                c.create_text(x, top + 5, text=text, anchor="w",
                              font=small, fill=BLACK)

        # Teal row headings
        for x, y, text in ((92, 7, "Long Integer value 1"),
                           (92, 127, "Long Integer value 2"),
                           (92, 223, "Long Integer result")):
            c.create_text(x + 1, y + 5.5, text=text, anchor="w",
                          font=self.font_bold, fill=TEAL)
        c.create_text(185, 94 + 5.5, text="Arithmetic", anchor="w",
                      font=self.font_bold, fill=TEAL)

        # Navy column captions
        for row in (1, 2, 3):
            cy = ROW_CTRL_TOPS[row] + 5.5
            c.create_text(220 + 73 / 2 - 1, cy, text="Binary", anchor="center",
                          font=self.font_normal, fill=NAVY)
            c.create_text(430 + 73 / 2 - 1, cy, text="Decimal", anchor="center",
                          font=self.font_normal, fill=NAVY)
            c.create_text(508 + 65 / 2 - 1, cy, text="Hex", anchor="center",
                          font=self.font_normal, fill=NAVY)

        # Radio buttons: crop-style 12x12 glyphs at (left+1, top+2)
        for key, (left, top, width, height, caption, hint) in RADIO_RECTS.items():
            img = self.images["radio_on" if key == self.radio else "radio_off"]
            img_item = c.create_image(left + 1, top + 2, anchor="nw", image=img)
            txt_item = c.create_text(left + 18, top + 7, text=caption,
                                     anchor="w", font=self.font_normal,
                                     fill=BLACK)
            self.radio_items[key] = (img_item, txt_item)

        # Push buttons
        for name in BUTTON_RECTS:
            self._draw_button(name)

        # Edit borders are drawn behind the real Tk Entry widgets.
        for key, (x, y, w, h) in EDIT_RECTS.items():
            edit_border(c, x, y, w, h)

    def _redraw_tag(self, tag):
        self.canvas.delete(tag)

    def _draw_button(self, name, pressed=False):
        action = name[:-1]
        caption = "Clear" if action == "Clear" else action.upper()
        font = self.font_bold if action == "Clear" else self.font_normal
        x, y, w, h, _hint = BUTTON_RECTS[name]
        tag = "btn_" + name
        self._redraw_tag(tag)
        button_face(self.canvas, x, y, w, h, pressed=pressed, tags=(tag,))
        dx = dy = (1 if pressed else 0)
        # The normal-weight captions sit one pixel left of the geometric
        # centre when drawn by Tk; compensate so they land on the original
        # pixels.  Both weights sit one pixel higher.
        xoff = 0 if font is self.font_bold else -1
        self.canvas.create_text(x + w / 2 + dx + xoff, y + h / 2 + dy - 1,
                                text=caption, anchor="center", font=font,
                                fill=BLACK, tags=(tag,))

    # ----- edit controls ---------------------------------------------------

    def _make_entry(self, key, left, top, width, height, initial,
                    limit=None, uppercase=False, readonly=False):
        var = tk.StringVar(master=self.root, value=initial)
        entry = tk.Entry(self.root, textvariable=var, font=self.font_normal,
                         bd=0, relief="flat", highlightthickness=0,
                         bg=BG, fg=BLACK, insertbackground="#3F3F3F",
                         insertwidth=1, selectbackground=HIGHLIGHT,
                         selectforeground=WHITE, readonlybackground=BG,
                         disabledbackground=BG, justify="left")
        if readonly:
            entry.configure(state="readonly")
        if limit is not None:
            def validate(proposed, lim=limit):
                return len(proposed) <= lim
            vcmd = (self.root.register(validate), "%P")
            entry.configure(validate="key", validatecommand=vcmd)
        entry._bw_var = var
        entry._bw_upper_guard = [False]
        entry.place(x=left + 2, y=top + 2, width=width - 4, height=height - 4)
        if uppercase:
            var.trace_add("write",
                          lambda *_args, v=var, e=entry: self._uppercase_var(v, e))
        self.entries[key] = entry
        return entry

    def _uppercase_var(self, var, entry):
        if entry._bw_upper_guard[0]:
            return
        value = var.get()
        upper = value.upper()
        if upper == value:
            return
        entry._bw_upper_guard[0] = True
        try:
            try:
                pos = entry.index("insert")
            except tk.TclError:
                pos = len(upper)
            var.set(upper)
            try:
                entry.icursor(min(pos, len(upper)))
            except tk.TclError:
                pass
        finally:
            entry._bw_upper_guard[0] = False

    def _set_entry_text(self, entry, text):
        var = entry._bw_var
        guard = entry._bw_upper_guard
        old_guard = guard[0]
        guard[0] = True
        validate_mode = str(entry.cget("validate"))
        if validate_mode != "none":
            entry.configure(validate="none")
        try:
            var.set(text)
        finally:
            if validate_mode != "none":
                entry.configure(validate=validate_mode)
            guard[0] = old_guard

    def _create_entries(self):
        for row in (1, 2):
            dec, hex_key = f"dec{row}", f"hex{row}"
            self._make_entry(dec, *EDIT_RECTS[dec], "0", limit=10)
            self._make_entry(hex_key, *EDIT_RECTS[hex_key], "00000000",
                             limit=8, uppercase=True)
        self._make_entry("resdec", *EDIT_RECTS["resdec"], "0", readonly=True)
        self._make_entry("reshex", *EDIT_RECTS["reshex"], "00000000", readonly=True)

    def _bind_events(self):
        c = self.canvas
        c.bind("<ButtonPress-1>", self._canvas_press)
        c.bind("<ButtonRelease-1>", self._canvas_release)
        c.bind("<ButtonPress-2>", self._canvas_other_click)
        c.bind("<ButtonPress-3>", self._canvas_other_click)
        c.bind("<Motion>", self._canvas_motion)
        c.bind("<Leave>", self._canvas_leave)

        for entry, row, parser in (
            (self.entries["dec1"], 1, parse_decimal),
            (self.entries["hex1"], 1, parse_hex),
            (self.entries["dec2"], 2, parse_decimal),
            (self.entries["hex2"], 2, parse_hex),
        ):
            handler = partial(self._enter_value, row, parser)
            entry.bind("<Return>", handler)
            entry.bind("<KP_Enter>", handler)

        entry_hints = {
            self.entries["dec1"]: "Type in a decimal value",
            self.entries["hex1"]: "Type in a hexadecimal value",
            self.entries["dec2"]: "Type in a decimal value",
            self.entries["hex2"]: "Type in a hexadecimal value",
            self.entries["resdec"]: "Result value in decimal format",
            self.entries["reshex"]: "Result value in hexadecimal format",
        }
        for entry, hint in entry_hints.items():
            entry.bind("<Enter>",
                       lambda _e, h=hint: self._set_hover_hint(h), add="+")
            entry.bind("<Leave>",
                       lambda _e: self._set_hover_hint(None), add="+")
            entry.bind("<ButtonPress>",
                       lambda _e: self._cancel_hint(), add="+")

    # ----- key / edit handlers --------------------------------------------

    def _enter_value(self, row, parser, event):
        value = parser(event.widget.get())
        if row == 1:
            self.value1 = value
        else:
            self.value2 = value
        self.update_display(row)
        return "break"

    # ----- display update --------------------------------------------------

    def update_bitmaps(self, row, value):
        value &= MASK32
        off = self.images["bit0"]
        on = self.images["bit1"]
        for bit in range(32):
            item = self.bit_items[(row, bit)]
            self.canvas.itemconfigure(item, image=on if (value >> bit) & 1 else off)

    def update_display(self, which=0):
        # Result is always recomputed from the current two values.
        if self.radio == "AND":
            self.result = self.value1 & self.value2
        elif self.radio == "OR":
            self.result = self.value1 | self.value2
        else:
            self.result = self.value1 ^ self.value2
        self.result &= MASK32

        if which in (1, 2):
            value = self.value1 if which == 1 else self.value2
            self._update_row(which, value, f"dec{which}", f"hex{which}")
        self._update_row(3, self.result, "resdec", "reshex")

    def _update_row(self, row, value, dec_key, hex_key):
        self._set_entry_text(self.entries[dec_key], str(to_signed(value)))
        self._set_entry_text(self.entries[hex_key], to_hex(value))
        self.update_bitmaps(row, value)

    # ----- button operations ----------------------------------------------

    def _do_button(self, name):
        row = 1 if name.endswith("1") else 2
        action = name[:-1]
        value = self.value1 if row == 1 else self.value2
        if action == "Clear":
            value = 0
        elif action == "Shl":
            value = (value << 1) & MASK32
        elif action == "Shr":
            value = (value & MASK32) >> 1       # logical (unsigned) shift
        elif action == "Not":
            value = (~value) & MASK32
        if row == 1:
            self.value1 = value
            self.update_display(1)
            self.entries["dec1"].focus_set()
        else:
            self.value2 = value
            self.update_display(2)
            self.entries["dec2"].focus_set()

    def _select_radio(self, key):
        self.radio = key
        on = self.images["radio_on"]
        off = self.images["radio_off"]
        for name, (img_item, _txt) in self.radio_items.items():
            self.canvas.itemconfigure(img_item, image=on if name == key else off)
        self.update_display(0)

    def _handle_bit_click(self, x, y):
        hit = hit_led(x, y)
        if hit is None or hit[0] == 3:
            return False
        row, bit = hit
        if row == 1:
            self.value1 ^= 1 << bit
        else:
            self.value2 ^= 1 << bit
        self.update_display(row)
        return True

    # ----- canvas mouse handling ------------------------------------------

    def _canvas_other_click(self, event):
        self._cancel_hint()
        self._handle_bit_click(event.x, event.y)
        return "break"

    def _canvas_press(self, event):
        self._cancel_hint()
        x, y = event.x, event.y
        name = hit_control(BUTTON_RECTS, x, y)
        if name is not None:
            self.pressed = ("button", name)
            self._draw_button(name, True)
            return "break"
        key = hit_control(RADIO_RECTS, x, y)
        if key is not None:
            self.pressed = ("radio", key)
            return "break"
        self.pressed = None
        self._handle_bit_click(x, y)
        return "break"

    def _canvas_release(self, event):
        pressed = self.pressed
        self.pressed = None
        if pressed is None:
            return "break"
        kind, name = pressed
        x, y = event.x, event.y
        if kind == "button":
            inside = hit_control(BUTTON_RECTS, x, y) == name
            self._draw_button(name, False)
            if inside:
                self._do_button(name)
        elif kind == "radio":
            inside = hit_control(RADIO_RECTS, x, y) == name
            if inside:
                self._select_radio(name)
        return "break"

    # ----- hints / tooltips ------------------------------------------------

    def _hint_at(self, x, y):
        for rects in (BUTTON_RECTS, RADIO_RECTS):
            key = hit_control(rects, x, y)
            if key is not None:
                return rects[key][-1]
        hit = hit_led(x, y)
        if hit is None:
            return None
        if hit[0] == 3:
            return "Result value in binary format"
        return "Click to set/clear the desired bit(s)"

    def _canvas_motion(self, event):
        self._set_hover_hint(self._hint_at(event.x, event.y))

    def _canvas_leave(self, _event):
        self._set_hover_hint(None)

    def _set_hover_hint(self, text):
        if text == self._hover_text:
            return
        self._cancel_hint()
        self._hover_text = text
        if text:
            self._hint_after = self.root.after(
                500, lambda t=text: self._show_hint(t))

    def _cancel_hint(self):
        if self._hint_after is not None:
            try:
                self.root.after_cancel(self._hint_after)
            except tk.TclError:
                pass
            self._hint_after = None
        if self._hint_window is not None:
            try:
                self._hint_window.destroy()
            except tk.TclError:
                pass
            self._hint_window = None
        self._hover_text = None

    def _show_hint(self, text):
        self._hint_after = None
        if self._hover_text != text:
            return
        try:
            px = self.root.winfo_pointerx()
            py = self.root.winfo_pointery()
            width = self.font_normal.measure(text) + 8
            height = 17
            sw = self.root.winfo_screenwidth()
            sh = self.root.winfo_screenheight()
            x = min(max(0, px + 12), max(0, sw - width))
            y = min(max(0, py + 20), max(0, sh - height))
            win = tk.Toplevel(self.root)
            win.withdraw()
            win.overrideredirect(True)
            win.configure(bg=BLACK)
            label = tk.Label(win, text=text, bg="#FFFFE1", fg=BLACK,
                             font=self.font_normal, bd=0, padx=3, pady=0,
                             anchor="w")
            label.pack(fill="both", expand=True, padx=1, pady=1)
            win.geometry("%dx%d+%d+%d" % (width, height, x, y))
            win.deiconify()
            win.lift()
            self._hint_window = win
        except tk.TclError:
            self._hint_window = None

# ---------------------------------------------------------------------------

def main():
    root = tk.Tk()
    BitwiseApp(root)
    root.mainloop()


if __name__ == "__main__":
    main()
