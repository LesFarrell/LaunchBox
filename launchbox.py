"""
GUI launcher that reads button definitions from a JSON config file.
Usage: python launchbox.py [config_file]
"""

import sys
import os
import json
import math
import base64
import shlex
import subprocess
import threading
import tkinter as tk
from tkinter import messagebox

# ── Config resolution ─────────────────────────────────────────────────────────

script_dir = os.path.dirname(os.path.abspath(__file__))
config_file = sys.argv[1] if len(sys.argv) > 1 else os.path.join(script_dir, "launchbox.json")

if not os.path.isfile(config_file):
    messagebox.showerror("LaunchBox Error", f"Config file not found:\n{config_file}")
    sys.exit(1)

try:
    with open(config_file, "r", encoding="utf-8") as f:
        entries = json.load(f)
except Exception as ex:
    messagebox.showerror("LaunchBox Error", f"Failed to parse config file:\n{ex}")
    sys.exit(1)

if not entries:
    messagebox.showwarning("LaunchBox", "No entries found in config file.")
    sys.exit(0)

# ── Palette ───────────────────────────────────────────────────────────────────

COL = {
    "BgDark":    "#1A1D23",
    "BgCard":    "#252830",
    "BgCardHov": "#3D424E",
    "Accent":    "#3B82F6",
    "AccentHov": "#60A5FA",
    "TextPrim":  "#E5E7EB",
    "TextMuted": "#6B7280",
    "TextMono":  "#86EF AC".replace(" ", ""),  # soft green — #86EFAC
    "Border":    "#37404 6".replace(" ", ""),  # #373C46
}

# fix the values (no spaces needed, just clear)
COL["TextMono"] = "#86EFAC"
COL["Border"]   = "#37404E"

# ── Layout constants ──────────────────────────────────────────────────────────

CARD_W = 280
CARD_H = 110
CARD_PAD = 12
GRID_GAP = 10
COLS = max(1, min(3, math.ceil(math.sqrt(len(entries)))))
ROWS = math.ceil(len(entries) / COLS)
HEADER_H = 60
FOOTER_H = 36
MARGIN = 16
MAX_ROWS_VISIBLE = 4

grid_content_h = ROWS * CARD_H + max(0, ROWS - 1) * GRID_GAP + MARGIN * 2
scroll_h = min(grid_content_h,
               MAX_ROWS_VISIBLE * CARD_H + max(0, MAX_ROWS_VISIBLE - 1) * GRID_GAP + MARGIN * 2)

form_w = COLS * CARD_W + max(0, COLS - 1) * GRID_GAP + MARGIN * 2
form_h = HEADER_H + scroll_h + FOOTER_H + 8

# ── Root window ───────────────────────────────────────────────────────────────

root = tk.Tk()
root.title("LaunchBox")
root.configure(bg=COL["BgDark"])
root.resizable(False, False)

# centre on screen
root.update_idletasks()
sw = root.winfo_screenwidth()
sh = root.winfo_screenheight()
x = (sw - form_w) // 2
y = (sh - form_h) // 2
root.geometry(f"{form_w}x{form_h}+{x}+{y}")

# ── Header ────────────────────────────────────────────────────────────────────

header = tk.Frame(root, bg=COL["BgDark"], width=form_w, height=HEADER_H)
header.place(x=0, y=0)

tk.Label(
    header, text="LAUNCHBOX",
    font=("Segoe UI", 13, "bold"),
    fg=COL["TextPrim"], bg=COL["BgDark"],
).place(x=MARGIN, y=12)

cfg_name = os.path.basename(config_file)
tk.Label(
    header,
    text=f"{len(entries)} commands loaded  ·  {cfg_name}",
    font=("Segoe UI", 8),
    fg=COL["TextMuted"], bg=COL["BgDark"],
).place(x=MARGIN, y=36)

# accent rule under header
tk.Frame(root, bg=COL["Border"], height=1, width=form_w).place(x=0, y=HEADER_H - 1)

# ── Scrollable canvas ─────────────────────────────────────────────────────────

outer = tk.Frame(root, bg=COL["BgDark"], width=form_w, height=scroll_h)
outer.place(x=0, y=HEADER_H)
outer.pack_propagate(False)

canvas = tk.Canvas(outer, bg=COL["BgDark"], highlightthickness=0,
                   width=form_w, height=scroll_h)
scrollbar = tk.Scrollbar(outer, orient="vertical", command=canvas.yview)
canvas.configure(yscrollcommand=scrollbar.set)

needs_scroll = grid_content_h > scroll_h
if needs_scroll:
    scrollbar.pack(side="right", fill="y")
canvas.pack(side="left", fill="both", expand=True)

inner = tk.Frame(canvas, bg=COL["BgDark"])
canvas_window = canvas.create_window((0, 0), window=inner, anchor="nw")

def _on_inner_configure(event):
    canvas.configure(scrollregion=canvas.bbox("all"))

inner.bind("<Configure>", _on_inner_configure)

def _on_mousewheel(event):
    canvas.yview_scroll(int(-1 * (event.delta / 120)), "units")

root.bind("<MouseWheel>", _on_mousewheel)

# ── Launch helper ─────────────────────────────────────────────────────────────

_CF_HIDDEN  = subprocess.CREATE_NO_WINDOW | subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
_CF_VISIBLE = subprocess.CREATE_NEW_CONSOLE | subprocess.CREATE_NEW_PROCESS_GROUP

def _do_launch(entry):
    hidden      = entry.get("runHidden", entry.get("hidden", False))
    script      = entry.get("script")
    command     = entry.get("command", "")
    args        = entry.get("arguments", entry.get("args", ""))
    working_dir = entry.get("workingDirectory", "")

    cwd = working_dir if working_dir and os.path.isdir(working_dir) else None
    cf  = _CF_HIDDEN if hidden else _CF_VISIBLE

    try:
        if script:
            encoded = base64.b64encode("\n".join(script).encode("utf-16-le")).decode("ascii")
            keep_open = entry.get("keepOpen", True)
            no_exit = [] if (hidden or not keep_open) else ["-NoExit"]
            subprocess.Popen(
                ["powershell.exe", *no_exit, "-EncodedCommand", encoded],
                cwd=cwd, creationflags=cf,
            )
        else:
            subprocess.Popen(
                [command, *shlex.split(args)] if args else [command],
                cwd=cwd, creationflags=cf,
            )
    except Exception as ex:
        root.after(0, lambda ex=ex: messagebox.showerror("LaunchBox Error",
                                                         f"Failed to launch:\n{ex}"))

def launch_entry(entry):
    threading.Thread(target=_do_launch, args=(entry,), daemon=True).start()

# ── Card builder ──────────────────────────────────────────────────────────────

def make_card(parent, entry, x, y):
    card = tk.Frame(parent, bg=COL["BgCard"], width=CARD_W, height=CARD_H,
                    cursor="hand2")
    card.place(x=x, y=y)
    card.pack_propagate(False)

    # Accent left bar (3 px wide canvas strip)
    accent_bar = tk.Canvas(card, width=3, height=CARD_H,
                           bg=COL["Accent"], highlightthickness=0)
    accent_bar.place(x=0, y=0)

    title_text = entry.get("title", "")
    desc_text  = entry.get("description", "")

    script = entry.get("script")
    command = entry.get("command", "")
    args    = entry.get("arguments", entry.get("args", ""))
    if script:
        cmd_text = "[script]  " + script[0].lstrip()
    else:
        cmd_text = command
        if args:
            cmd_text += " " + args
    if len(cmd_text) > 38:
        cmd_text = cmd_text[:35] + "…"

    dir_text = entry.get("workingDirectory") or "(default dir)"
    if len(dir_text) > 34:
        dir_text = "…" + dir_text[-31:]

    lbl_title = tk.Label(card, text=title_text,
                         font=("Segoe UI", 10, "bold"),
                         fg=COL["TextPrim"], bg=COL["BgCard"],
                         anchor="w")
    lbl_title.place(x=CARD_PAD, y=CARD_PAD, width=CARD_W - CARD_PAD * 2, height=18)

    lbl_desc = tk.Label(card, text=desc_text,
                        font=("Segoe UI", 8),
                        fg=COL["TextMuted"], bg=COL["BgCard"],
                        anchor="w")
    lbl_desc.place(x=CARD_PAD, y=34, width=CARD_W - CARD_PAD * 2, height=16)

    lbl_cmd = tk.Label(card, text=cmd_text,
                       font=("Consolas", 8),
                       fg=COL["TextMono"], bg=COL["BgCard"],
                       anchor="w")
    lbl_cmd.place(x=CARD_PAD, y=55, width=CARD_W - CARD_PAD * 2, height=16)

    lbl_dir = tk.Label(card, text="▶ " + dir_text,
                       font=("Segoe UI", 8),
                       fg=COL["TextMuted"], bg=COL["BgCard"],
                       anchor="w")
    lbl_dir.place(x=CARD_PAD, y=76, width=CARD_W - CARD_PAD * 2, height=16)

    labels = [lbl_title, lbl_desc, lbl_cmd, lbl_dir]
    widgets = [card, accent_bar] + labels

    def _set_bg(bg):
        card.configure(bg=bg)
        for w in labels:
            w.configure(bg=bg)

    def on_click(event, e=entry):
        _set_bg(COL["Accent"])
        root.after(120, lambda: _set_bg(COL["BgCardHov"]))
        launch_entry(e)

    def on_enter(event):
        _set_bg(COL["BgCardHov"])

    def on_leave(event):
        _set_bg(COL["BgCard"])

    for w in widgets:
        w.bind("<ButtonPress-1>", on_click)
        w.bind("<Enter>", on_enter)
        w.bind("<Leave>", on_leave)

# ── Populate grid ─────────────────────────────────────────────────────────────

for i, entry in enumerate(entries):
    col_idx = i % COLS
    row_idx = i // COLS
    cx = MARGIN + col_idx * (CARD_W + GRID_GAP)
    cy = MARGIN + row_idx * (CARD_H + GRID_GAP)
    make_card(inner, entry, cx, cy)

# force inner frame to correct size so canvas scroll region is right
inner.update_idletasks()
inner.configure(
    width=COLS * CARD_W + max(0, COLS - 1) * GRID_GAP + MARGIN * 2,
    height=grid_content_h,
)

# ── Footer ────────────────────────────────────────────────────────────────────

footer_y = form_h - FOOTER_H

tk.Frame(root, bg=COL["Border"], height=1, width=form_w).place(x=0, y=footer_y)

tk.Label(
    root,
    text="Click a card to launch  ·  ESC to close",
    font=("Segoe UI", 8),
    fg=COL["TextMuted"], bg=COL["BgDark"],
).place(x=MARGIN, y=footer_y + 10)

def edit_config():
    subprocess.Popen(["notepad.exe", config_file])

def reload_config():
    root.destroy()
    subprocess.Popen([sys.executable, os.path.abspath(__file__), config_file])

btn_style = dict(
    font=("Segoe UI", 8),
    fg=COL["TextMuted"],
    bg=COL["BgCard"],
    activeforeground=COL["TextPrim"],
    activebackground=COL["BgCardHov"],
    relief="flat",
    bd=1,
    cursor="hand2",
    highlightbackground=COL["Border"],
    highlightthickness=1,
)

btn_edit = tk.Button(root, text="Edit Config", command=edit_config, **btn_style)
btn_edit.place(x=form_w - 244, y=footer_y + 7, width=90, height=22)

btn_reload = tk.Button(root, text="Reload Config", command=reload_config, **btn_style)
btn_reload.place(x=form_w - 126, y=footer_y + 7, width=110, height=22)

# ── Key bindings ──────────────────────────────────────────────────────────────

root.bind("<Escape>", lambda e: root.destroy())

# ── Run ───────────────────────────────────────────────────────────────────────

root.mainloop()
