"""Local geometry for the camera's individual stills LCD items.

Coordinates are local to the icon. The camera supplies all positions, values,
colours, visibility, touch areas and draw order.
"""

import sys
from functools import lru_cache
from pathlib import Path

import horizontal
from PySide6.QtCore import Qt
from PySide6.QtGui import QPainterPath, QRawFont, QTransform

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from hui_font import menu_font, validate_text


@lru_cache(None)
def font(weight):
    return QRawFont.fromFont(menu_font(100, {"regular": 400, "medium": 600, "bold": 700}[weight]))


def glyph_outline(face, index):
    """Join overlapping strokes before reversing text for a knockout badge."""
    outline = face.pathForGlyph(index)
    # Variable font contours may overlap, e.g. the bar crosses both stems of A.
    # Preserve the original curves for simple glyphs and ordinary counters.
    outer = []
    for contour in outline.toSubpathPolygons():
        area = sum(a.x() * b.y() - b.x() * a.y()
                   for a, b in zip(contour, list(contour)[1:]))
        if area <= 0:
            continue
        if any(stroke.intersects(contour) for stroke in outer):
            outline.setFillRule(Qt.FillRule.WindingFill)
            return outline.simplified()
        outer.append(contour)
    return outline


def label(text, x, y, width, height, weight="medium"):
    validate_text(text)
    f = font(weight)
    run = f.glyphIndexesForString(text)
    src = QPainterPath()
    pen = 0
    for glyph, advance in zip(run, f.advancesForGlyphIndexes(run)):
        src.addPath(glyph_outline(f, glyph).translated(pen, 0))
        pen += advance.x()
    box = src.boundingRect()
    t = QTransform()
    t.translate(x, y)
    t.scale(width / box.width(), height / box.height())
    t.translate(-box.x(), -box.y())
    return t.map(src)


def inverse(text, x, y, w, h, px, py):
    p = QPainterPath()
    p.addRoundedRect(x, y, w, h, 1.3, 1.3)
    glyph = label(text, x + px, y + py, w - 2 * px, h - 2 * py, "bold")
    # Counter-wind the text so the native fill rule also works for badges.
    p.addPath(glyph.toReversed())
    return p


def disc(x, y, r):
    p = QPainterPath()
    p.addEllipse(x - r, y - r, 2 * r, 2 * r)
    return p


def brackets():
    # Both brackets belong to the original card indicator. Stretch the gap
    # with the number of remaining-shot digits; no independent sprites.
    p = QPainterPath()
    p.moveTo(2.25, 4)
    for x, y in [
        (2.25, 6),
        (1.2, 6),
        (1.2, 30),
        (2.25, 30),
        (2.25, 32),
        (0.6, 32),
        (0.6, 4),
    ]:
        p.lineTo(x, y)
    p.closeSubpath()
    other = QTransform(-1, 0, 0, 1, 28, 0).map(p)
    p.addPath(other)
    return p


def auto_white_balance():
    p = label("A", 8, 1, 20, 20, "medium")
    p.addPath(label("WB", 4, 23, 28, 12, "medium"))
    return p


def external_power():
    # Power connector. A battery level cannot be inferred from AC power.
    p = QPainterPath()
    p.moveTo(3, 10)
    p.lineTo(21, 10)
    p.lineTo(21, 16)
    p.cubicTo(21, 27, 3, 27, 3, 16)
    p.closeSubpath()
    p.addRect(6, 2, 2.6, 8.25)
    p.addRect(15.4, 2, 2.6, 8.25)
    p.addRect(10.6, 23.5, 2.8, 10)
    return p


def design(name, icon):
    paths = horizontal.design(name, icon)
    if paths:
        return (8 if "_CUR3_" in name else 11), paths
    if name in {
        "ICO_HDR200_OL",
        "ICO_HDR400_OL",
        "ICO_HDR800_OL",
        "ICO_HDR800PLUS_OL",
        "ICO_HDRAUTO_OL",
    }:
        return 11, [(1, inverse("HDR", 0.8, 7, 34.4, 22, 4, 4), 0.48)]
    if len(icon.paths) != 2:
        return None
    key = name.removeprefix("ICO_")
    if key.endswith("_OL"):
        key = key[:-3]
    elif not (key.endswith("_MODE") or key.startswith("NUM_14_30_")):
        return None
    layer = 11
    stroke = 0.66
    if key in {"A_MODE", "S_MODE", "M_MODE", "P_MODE"}:
        layer = 9
        w = {"A": 22, "M": 24, "S": 17, "P": 18}[key[0]]
        p = label(key[0], 18 - w / 2, 4, w, 22, "bold")
    elif key in {
        "FNUM", "ISO_EX", "ISO_EX_AUTO", "ISO_EX_H", "ISO_EX_L",
        "ISO_AUTO1", "ISO_AUTO2", "ISO_AUTO3",
    }:
        layer = 9
        if key == "FNUM":
            p = label("f/", 1, 3, 22, 23.5, "regular")
        elif key == "ISO_EX":
            p = label("ISO", 1, 5, 34, 20, "regular")
        else:
            which = {
                "ISO_EX_AUTO": "AUTO", "ISO_EX_H": "H", "ISO_EX_L": "L",
                "ISO_AUTO1": "A1", "ISO_AUTO2": "A2", "ISO_AUTO3": "A3",
            }[key]
            padding = {1: 5, 2: 2.5, 4: 1.2}[len(which)]
            p = inverse(which, 0.3, 5, 16, 20, padding, 4)
            p.addPath(label("ISO", 18, 6, 17.5, 18, "regular"))
    elif key.startswith("NUM_14_30_"):
        char = key.removeprefix("NUM_14_30_")
        if len(char) == 1 and char.isdigit():
            w = 7.6 if char == "1" else 13
            p = label(char, 7 - w / 2, 5, w, 20.5, "regular")
        elif char == "PERIOD":
            p = disc(3, 23.8, 1.8)
        elif char == "WQUOTATION":
            p = label('"', 2, 5, 10, 7)
        elif char in {"S_SMALL", "M_SMALL"}:
            p = label(char[0].lower(), 1, 10, icon.width - 2, 15)
        else:
            return None
    elif key in {"AF_C", "AF_S"}:
        p = inverse("AF", 0.6, 9, 23, 17.5, 4, 3.6)
        p.addPath(label(key[-1], 25.5, 12, 10, 11.5))
        stroke = 0.46
    elif key == "EL":
        p = inverse("AE-L", 0.35, 1.6, 13.3, 26.8, 1.1, 4.6)
        stroke = 0.22
    elif key == "AFL":
        p = inverse("AF-L", 0.75, 0.6, 34.5, 12.8, 3.2, 2.2)
        stroke = 0.43
    elif key in {"FACE", "FACE_AFC"}:
        p = QPainterPath()
        for cx, cy, r in ((13, 9, 5.8), (24.5, 8, 4.6)):
            p.addPath(disc(cx, cy, r))
            p.addPath(disc(cx, cy, r - 1.7).toReversed())
        p.moveTo(2, 28)
        p.cubicTo(2, 12, 24, 12, 24, 28)
        p.closeSubpath()
        hole = QPainterPath()
        hole.moveTo(4, 26.2)
        hole.cubicTo(6, 15, 20, 15, 22, 26.2)
        hole.closeSubpath()
        p.addPath(hole.toReversed())
        p.moveTo(21, 16)
        p.cubicTo(25, 13, 34, 17, 34, 26)
        p.lineTo(26, 26)
        p.lineTo(25.5, 24.2)
        p.lineTo(32, 24.2)
        p.cubicTo(31, 18, 26, 16, 23, 17)
        p.closeSubpath()
    elif key == "MF":
        p = inverse("MF", 9, 9, 26, 17.5, 4, 3.6)
        stroke = 0.46
    elif key in {"SD1_ON", "SD2_ON"}:
        p = brackets()
        stroke = 0.28
    elif key in {
        "PIXEL_L", "PIXEL_M", "PIXEL_S", "RAW",
        "PIXEL_RAW_L", "PIXEL_RAW_M", "PIXEL_RAW_S",
        "PIXEL_RAWOFF_L", "PIXEL_RAWOFF_M", "PIXEL_RAWOFF_S",
    }:
        p = auto_white_balance()
    elif key in {"F2", "N", "SF"}:
        p = external_power()
    else:
        return None
    return layer, [(1, p, stroke)]
