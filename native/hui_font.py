"""Use one pinned OFL font for the menu bitmaps and icon contours."""

import hashlib
from functools import lru_cache
from pathlib import Path

from PySide6.QtGui import QFont, QFontDatabase, QRawFont

FONT_PATH = Path(__file__).resolve().parents[1] / ".work/fonts/NotoSansSC.ttf"
FONT_SHA256 = "a3041811a78c361b1de50f953c805e0244951c21c5bd412f7232ef0d899af0da"


@lru_cache(maxsize=1)
def load_font():
    if not FONT_PATH.is_file():
        raise FileNotFoundError(f"Install Noto Sans SC as described in README.md at {FONT_PATH}")
    data = FONT_PATH.read_bytes()
    if hashlib.sha256(data).hexdigest() != FONT_SHA256:
        raise ValueError("Unexpected Noto Sans SC version")
    font_id = QFontDatabase.addApplicationFontFromData(data)
    if font_id < 0 or "Noto Sans SC" not in QFontDatabase.applicationFontFamilies(font_id):
        raise RuntimeError("Cannot register Noto Sans SC")
    raw = QRawFont(str(FONT_PATH), 100)
    if not raw.isValid():
        raise RuntimeError("Cannot read Noto Sans SC")
    return raw


@lru_cache(maxsize=256)
def menu_font(px, weight, tracking=0):
    expected = load_font()
    f = QFont("Noto Sans SC")
    f.setStyleStrategy(QFont.StyleStrategy.NoSubpixelAntialias | QFont.StyleStrategy.NoFontMerging)
    f.setPixelSize(int(px))
    f.setWeight(QFont.Weight(weight))
    if tracking:
        f.setLetterSpacing(QFont.AbsoluteSpacing, tracking)
    actual = QRawFont.fromFont(f)
    if not actual.isValid() or actual.familyName() != expected.familyName() or any(
        expected.fontTable(tag) != actual.fontTable(tag) for tag in ("head", "name")
    ):
        raise RuntimeError("The font engine substituted another font")
    return f


def validate_text(value):
    raw = load_font()
    missing = {f"U+{ord(ch):04X}" for ch in value if not raw.supportsCharacter(ord(ch))}
    if missing:
        raise ValueError("Missing glyphs in Noto Sans SC " + ", ".join(sorted(missing)))
