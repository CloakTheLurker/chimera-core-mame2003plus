#!/usr/bin/env python3
"""Writes the three files the panel decides, from waterbox/panel.txt.

A core's controls are declared once for the package in waterbox.config: the
names Chimera shows, the mnemonics a movie writes, and the header of each
axis. The driver needs the same list to reach the emulator's input states.
Keeping the list in one text file and writing all of it from here means the
three can never disagree.

usage: gen-panel.py [--check]
  --check  write nothing; fail if any generated file differs from what is
           committed, which is what the test script asks.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

BUTTON_MNEMONIC = {
    "Up": "U", "Down": "D", "Left": "L", "Right": "R",
    "Start": "S", "Coin": "C",
    "Button 1": "A", "Button 2": "B", "Button 3": "X", "Button 4": "Y",
    "Button 5": "K", "Button 6": "J", "Button 7": "1", "Button 8": "2",
    "Button 9": "3", "Button 10": "4",
}
AXIS_HEADER = {
    "Left Stick X": "LX", "Left Stick Y": "LY",
    "Right Stick X": "RX", "Right Stick Y": "RY",
    "Mouse X": "MX", "Mouse Y": "MY",
    "Lightgun X": "GX", "Lightgun Y": "GY",
}

PAD_STICK = {
    "Up": "J{p} POV0U, X{p} DpadUp, X{p} LStickUp",
    "Down": "J{p} POV0D, X{p} DpadDown, X{p} LStickDown",
    "Left": "J{p} POV0L, X{p} DpadLeft, X{p} LStickLeft",
    "Right": "J{p} POV0R, X{p} DpadRight, X{p} LStickRight",
}
PAD_BUTTONS = ["X{p} X", "X{p} A", "X{p} B", "X{p} Y", "X{p} LeftShoulder", "X{p} RightShoulder"]


def read_panel():
    buttons, axes = [], []
    with open(os.path.join(HERE, "panel.txt")) as f:
        for line in f:
            word = line.split()
            if not word or word[0].startswith("#"):
                continue
            if word[0] == "button" and len(word) >= 3:
                buttons.append((word[1], " ".join(word[2:])))
            elif word[0] == "axis" and len(word) >= 5:
                player, lo, hi = word[1], int(word[-2]), int(word[-1])
                axes.append((player, " ".join(word[2:-2]), "", lo, hi))
            else:
                raise SystemExit("panel.txt: cannot read %r" % line.rstrip())
    return buttons, axes


def default_bindings(buttons):
    names = {"P%d %s" % (p, b) for p in range(1, 9) for b in BUTTON_MNEMONIC}
    bind = {}
    for p in range(1, 9):
        for button in BUTTON_MNEMONIC:
            name = "P%d %s" % (p, button)
            if p == 1 and button in PAD_STICK:
                bind[name] = ("Up, " if button == "Up" else
                              "Down, " if button == "Down" else
                              "Left, " if button == "Left" else "Right, ") + PAD_STICK[button].format(p=p)
            elif button in PAD_STICK:
                bind[name] = PAD_STICK[button].format(p=p)
            elif button == "Start":
                bind[name] = "Number1, J1 B10, X1 Start" if p == 1 else "J{p} B10, X{p} Start".format(p=p)
            elif button == "Coin":
                bind[name] = "Number5, J1 B9, X1 Back" if p == 1 else "J{p} B9, X{p} Back".format(p=p)
            elif button.startswith("Button "):
                n = int(button.split()[1])
                if n <= 6:
                    key = "Z X C A S D".split()[n - 1] if p == 1 else ""
                    pad = PAD_BUTTONS[n - 1].format(p=p)
                    bind[name] = (key + ", " + pad) if key else pad
                else:
                    bind[name] = ""
            else:
                bind[name] = ""
    assert set(bind) == names
    return bind


def panel_include(buttons, axes):
    tokens, ranges = [], []
    for p, b in buttons:
        tokens.append("%s %s" % (p, b))
    for p, a, _unit, lo, hi in axes:
        token = "%s %s" % (p, a)
        tokens.append(token)
        ranges.append((token, lo, hi))
    out = []
    out.append("// written by gen-panel.py from waterbox/panel.txt")
    out.append("static const char *const kPanelList[] = {%s nullptr };"
               % "".join(' "%s",' % t for t in tokens))
    out.append("struct panel_axis { const char *token; int lo, hi; };")
    out.append("static const panel_axis kPanelAxes[] = {%s { nullptr, 0, 0 } };"
               % "".join(' { "%s", %d, %d },' % r for r in ranges))
    return "\n".join(out) + "\n"


def config(buttons, axes):
    mnemonics = {b: BUTTON_MNEMONIC[b] for _p, b in buttons}
    headers = {}
    names = ["%s %s" % (p, b) for p, b in buttons]
    axis_names = ["%s %s" % (p, a) for p, a, _u, _l, _h in axes]
    return {
        "coreName": "MAME 2003-Plus",
        "systemId": "ARCADE",
        "systemNames": {"ARCADE": "Arcade"},
        "author": "The MAME 2003-Plus team; Chimera port",
        "url": "https://github.com/ToolAssisted-run/chimera-core-mame2003plus",
        "runsOn": ["windows-x86_64", "linux-x86_64", "macos-x86_64"],
        "romFile": "game",
        "deterministic": True,
        "suggestSettings": True,
        "memoryLayoutMiB": [1024, 8, 16, 64, 1024],
        "_memoryLayoutMiB_note": "sbrk, sealed, invisible, plain, mmap. This is room, not use: memory is taken as a machine touches it. MAME 2003-Plus holds a game's ROMs in memory whole; a small board's savestate is a few megabytes.",
        "video": {
            "width": 2048,
            "height": 2048,
            "virtualWidth": 640,
            "virtualHeight": 480,
            "vsyncNumerator": 60000,
            "vsyncDenominator": 1000,
            "getBgra": "GetVideoBgra",
        },
        "audio": {
            "rate": 48000,
            "samplesPerFrame": 4096,
            "channels": 2,
            "get": "GetAudio",
        },
        "lag": {"inputWasRead": "InputWasRead"},
        "extensions": {},
        "input": {
            "name": "Arcade Panel",
            "buttons": names,
            "mnemonics": mnemonics,
            "headers": headers,
            "axes": [
                {"name": "%s %s" % (p, a), "min": lo, "max": hi,
                 "neutral": 0, "header": "%s%s" % (p[1:], AXIS_HEADER[a])}
                for p, a, _u, lo, hi in axes
            ],
        },
        "settings": [],
        "firmware": [],
    }


def write(path, text, check):
    if check:
        with open(path) as f:
            if f.read() != text:
                raise SystemExit("%s is not what panel.txt says" % os.path.relpath(path, ROOT))
    else:
        with open(path, "w") as f:
            f.write(text)


def main():
    check = "--check" in sys.argv[1:]
    buttons, axes = read_panel()
    write(os.path.join(HERE, "panel-list.inc"), panel_include(buttons, axes), check)
    cfg = config(buttons, axes)
    write(os.path.join(HERE, "waterbox.config"),
          json.dumps(cfg, indent=1, ensure_ascii=True) + "\n", check)
    binds = {
        "_comment": "Player 1 on the arrows and Z X C A S D as well as the first pad; the other pads' start, coin and buttons; everything else ships unbound.",
        "AllTrollers": {"Arcade Panel": default_bindings(buttons)},
        "AllTrollersAutoFire": {"Arcade Panel": {}},
        "AllTrollersAnalog": {"Arcade Panel": {}},
    }
    write(os.path.join(HERE, "default_keybinds.json"),
          json.dumps(binds, indent=1, ensure_ascii=True) + "\n", check)


if __name__ == "__main__":
    main()
