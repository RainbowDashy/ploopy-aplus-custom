#!/usr/bin/env python3
"""Patch upstream ploopyco/aplus QMK definitions to add a virtual Row 1 (8 NO_PIN keys)
and LAYOUT_compass so VIA displays a 3x3 gesture direction compass beside the 8 buttons.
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

    # 1. Add virtual Row 1 (8 x null => NO_PIN) to rev2_001/keyboard.json
    kb_data = load_lenient_json(kb_json_path)
    direct = kb_data["matrix_pins"]["direct"]
    if len(direct) == 1:
        direct.append([None] * len(direct[0]))
    if len(direct) != 2 or len(direct[0]) != 8 or len(direct[1]) != 8 or not all(p is None for p in direct[1]):
        raise RuntimeError(f"Unexpected patched direct matrix shape in {kb_json_path}: {direct!r}")
    kb_json_path.write_text(json.dumps(kb_data, indent=4) + "\n", encoding="utf-8")

    # 2. Add LAYOUT_compass (Row 0 physical buttons + Row 1 virtual 3x3 compass) to info.json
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
        ]
    }
    assert len(info_data["layouts"]["LAYOUT_compass"]["layout"]) == 16
    info_json_path.write_text(json.dumps(info_data, indent=4) + "\n", encoding="utf-8")
    print(f"Patched {kb_json_path} (rows={len(direct)}, cols={len(direct[0])}) and {info_json_path}")


if __name__ == "__main__":
    main()
