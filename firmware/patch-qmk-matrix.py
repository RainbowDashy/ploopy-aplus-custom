#!/usr/bin/env python3
"""Patch upstream ploopyco/aplus QMK definitions to add virtual Row 1 (3x3 gesture compass),
virtual Row 2 (left/right rotary wheel turn slots), and LAYOUT_compass for VIA.
"""

import json
import pathlib
import re
import sys


def load_lenient_json(path: pathlib.Path) -> dict:
    text = path.read_text(encoding="utf-8")
    try:
        import hjson  # Installed by QMK's requirements.txt; parses JSON5/comments cleanly.

        return hjson.loads(text)
    except ImportError:
        cleaned = re.sub(r",(\s*[}\]])", r"\1", text)
        return json.loads(cleaned)


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: {sys.argv[0]} <qmk_firmware_dir>")

    qmk_dir = pathlib.Path(sys.argv[1])
    aplus_dir = qmk_dir / "keyboards" / "ploopyco" / "aplus"
    kb_json_path = aplus_dir / "rev2_001" / "keyboard.json"
    info_json_path = aplus_dir / "info.json"

    # 1. Add virtual Row 1 (compass) & Row 2 (rotary wheels) (8 x null => NO_PIN each)
    kb_data = load_lenient_json(kb_json_path)
    direct = kb_data["matrix_pins"]["direct"]
    while len(direct) < 3:
        direct.append([None] * len(direct[0]))
    if (
        len(direct) != 3
        or any(len(row) != 8 for row in direct)
        or not all(p is None for row in direct[1:] for p in row)
    ):
        raise RuntimeError(f"Unexpected patched direct matrix shape in {kb_json_path}: {direct!r}")
    kb_json_path.write_text(json.dumps(kb_data, indent=4) + "\n", encoding="utf-8")

    # 2. Add LAYOUT_compass (Row 0 physical buttons + Row 1 compass + Row 2 wheel turns) to info.json
    info_data = load_lenient_json(info_json_path)
    info_data["layouts"]["LAYOUT_compass"] = {
        "layout": [
            {"matrix": [0, 1], "label": "Top Left Left", "x": 0, "y": 0, "h": 2},
            {"matrix": [0, 2], "label": "Top Left", "x": 1.25, "y": 0, "h": 1.25},
            {"matrix": [0, 3], "label": "Top Right", "x": 2.5, "y": 0, "h": 1.25},
            {"matrix": [0, 4], "label": "Top Right Right", "x": 3.75, "y": 0, "h": 2},
            {"matrix": [0, 0], "label": "Bottom Left", "x": 0, "y": 2.25, "w": 1.75, "h": 2},
            {"matrix": [0, 5], "label": "Bottom Right", "x": 3, "y": 2.25, "w": 1.75, "h": 2},
            {"matrix": [0, 6], "label": "Knob Left", "x": 0.5, "y": 4.5, "w": 1.5, "h": 1.5},
            {"matrix": [0, 7], "label": "Knob Right", "x": 2.75, "y": 4.5, "w": 1.5, "h": 1.5},
            {"matrix": [1, 5], "label": "Gesture NW", "x": 6, "y": 1},
            {"matrix": [1, 6], "label": "Gesture N", "x": 7.25, "y": 1},
            {"matrix": [1, 7], "label": "Gesture NE", "x": 8.5, "y": 1},
            {"matrix": [1, 4], "label": "Gesture W", "x": 6, "y": 2.25},
            {"matrix": [1, 0], "label": "Gesture E", "x": 8.5, "y": 2.25},
            {"matrix": [1, 3], "label": "Gesture SW", "x": 6, "y": 3.5},
            {"matrix": [1, 2], "label": "Gesture S", "x": 7.25, "y": 3.5},
            {"matrix": [1, 1], "label": "Gesture SE", "x": 8.5, "y": 3.5},
            {"matrix": [2, 0], "label": "Left Wheel CCW", "x": 0.2, "y": 6.25},
            {"matrix": [2, 1], "label": "Left Wheel CW", "x": 1.25, "y": 6.25},
            {"matrix": [2, 2], "label": "Right Wheel CCW", "x": 2.5, "y": 6.25},
            {"matrix": [2, 3], "label": "Right Wheel CW", "x": 3.55, "y": 6.25},
        ]
    }
    assert len(info_data["layouts"]["LAYOUT_compass"]["layout"]) == 20
    info_json_path.write_text(json.dumps(info_data, indent=4) + "\n", encoding="utf-8")
    print(f"Patched {kb_json_path} (rows={len(direct)}, cols={len(direct[0])}) and {info_json_path}")


if __name__ == "__main__":
    main()
