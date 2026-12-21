"""Check standalone menu generation and vector labels without device files."""

import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HERE = ROOT / "native"
LIVE = HERE / "card/live"
BUILD = HERE / ".build"


def run(*argv):
    subprocess.run([sys.executable, "-B", *argv], cwd=ROOT, check=True)


def check_fonts():
    from PySide6.QtGui import QGuiApplication

    sys.path.insert(0, str(LIVE))
    from design import label
    from hui_font import validate_text

    app = QGuiApplication.instance() or QGuiApplication([])
    for weight in ("regular", "medium", "bold"):
        for name in ("ISO", "WB", "f/", "A", "0", "−", "12800", "自动"):
            if label(name, 0, 0, 64, 24, weight).isEmpty():
                raise RuntimeError(f"Missing vector label {name!r} for {weight}")
    try:
        validate_text("\U0010ffff")
    except ValueError:
        pass
    else:
        raise RuntimeError("Unsupported characters must fail the build")
    app.processEvents()


def check_parent_labels(text):
    # The mask advance excludes four points of padding on each side.
    # Check both languages without reading any rendered screen.
    widths = {
        name: int(w) - 8
        for name, w in re.findall(r"\[IMG_D_(\w+)\] = \{ [^,]+, (\d+),", text)
    }

    def check(title, prefix, rows, left, right):
        for row in rows:
            label = f"{prefix}_{row}"
            gap = right - left - widths[title] - widths[label]
            if gap < 16:
                raise ValueError(f"Only {gap} points between {title} and {label}")

    for lang, suffix in enumerate(("_EN", "")):
        value = f"CURRENT_{lang}"
        check(f"PREF{suffix}_4", value, range(4), 51, 918)
        check(f"PREF{suffix}_5", value, range(4, 10), 51, 918)
        check(f"PREF{suffix}_0", value, range(10, 13), 149, 972)
        check(f"PREF{suffix}_1", value, range(13, 15), 149, 972)
        check(f"ROW{suffix}_19", value, range(15, 23), 149, 972)
        check(f"SH_{lang}_13", f"SH_{lang}", range(14, 17), 580, 910)
        for group, rows in enumerate((range(4), range(4, 9), range(9, 16))):
            check(f"ROW{suffix}_{4 + group}", f"AF_VALUE{suffix}", rows, 51, 918)


def main():
    os.environ["QT_QPA_PLATFORM"] = "offscreen"
    BUILD.mkdir(exist_ok=True)
    check_fonts()
    run(LIVE / "test_catalog.py")
    run(HERE / "bake.py", "--card", "--live")
    packed = BUILD / "live/dashboard_assets.h"
    run(LIVE / "compact_masks.py", BUILD / "dashboard_assets.h", packed)
    text = packed.read_text(encoding="ascii")
    check_parent_labels(text)
    for bank in ("coverage", "font_tail"):
        body = re.search(rf"\b{bank}\[\][^{{]*\{{([^}}]+)\}}", text)
        if not body:
            raise RuntimeError(f"Missing {bank}")
        count = len(re.findall(r"\d+", body[1]))
        print(f"{bank} uses {count} bytes")
        if bank == "font_tail" and count > 98304:
            raise RuntimeError("Catalog glyphs exceed the available space")
    # The host-only pages test compiles against the non-Live symbol set.
    run(HERE / "bake.py", "--card")


if __name__ == "__main__":
    main()
