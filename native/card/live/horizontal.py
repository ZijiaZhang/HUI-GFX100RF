"""Local paths for the 1.14 LCD's horizontal three-stop exposure gauge."""

import re

from PySide6.QtGui import QPainterPath

WIDTH, HEIGHT = 216, 40
_CENTER = WIDTH // 2
_PITCH = 9.5  # space on both ends for the signed readings at ±3.0
_BOTTOM = HEIGHT - 1.5
_CURSOR = re.compile(r"ICO_HOSEI_CUR3_([1-9]|1[0-9])_LCD_OL")


def _tick(path, thirds):
    if thirds == 0:
        width, length = 3.5, 14.5
    elif thirds % 3 == 0:
        width, length = 3.25, 13.5
    else:
        width, length = 2.75, 9.5
    x = _CENTER + thirds * _PITCH
    path.addRect(x - width / 2, _BOTTOM - length, width, length)


def _polygon(path, *points):
    path.moveTo(*points[0])
    for point in points[1:]:
        path.lineTo(*point)
    path.closeSubpath()


def _digit(number):
    # Tabular 10 x 15 numerals. Only these five glyphs can occur in the 19
    # native states. Compact cubic contours keep each cursor self-contained.
    p = QPainterPath()
    if number == 0:
        p.moveTo(5, 0)
        p.cubicTo(8.25, 0, 10, 2.7, 10, 7.5)
        p.cubicTo(10, 12.3, 8.25, 15, 5, 15)
        p.cubicTo(1.75, 15, 0, 12.3, 0, 7.5)
        p.cubicTo(0, 2.7, 1.75, 0, 5, 0)
        # Counter-wind the inner contour for the stock nonzero fill rule.
        p.moveTo(5, 2)
        p.cubicTo(3.25, 2, 2.4, 4, 2.4, 7.5)
        p.cubicTo(2.4, 11, 3.25, 13, 5, 13)
        p.cubicTo(6.75, 13, 7.6, 11, 7.6, 7.5)
        p.cubicTo(7.6, 4, 6.75, 2, 5, 2)
    elif number == 1:
        _polygon(
            p, (1.6, 2.5), (5.7, 0), (7, 0), (7, 15), (4.6, 15), (4.6, 3.1), (1.6, 4.9)
        )
    elif number == 2:
        p.moveTo(0.6, 1.5)
        p.cubicTo(4.15, -1.25, 9.55, -0.15, 9.55, 4.3)
        p.cubicTo(9.55, 7.5, 6.75, 9.45, 3.45, 12.9)
        p.lineTo(10, 12.9)
        p.lineTo(10, 15)
        p.lineTo(0.25, 15)
        p.lineTo(0.25, 13.15)
        p.cubicTo(3.15, 9.8, 7.1, 6.75, 7.1, 4.5)
        p.cubicTo(7.1, 1.85, 3.85, 1.15, 0.6, 4.05)
        p.closeSubpath()
    elif number == 3:
        p.moveTo(0.85, 1.1)
        p.cubicTo(4.5, -1.1, 9.35, 0.15, 9.35, 3.8)
        p.cubicTo(9.35, 5.6, 8.25, 6.8, 6.7, 7.25)
        p.cubicTo(8.85, 7.6, 9.85, 8.8, 9.85, 10.7)
        p.cubicTo(9.85, 14.45, 4.9, 16.35, 0.45, 14)
        p.lineTo(0.45, 11.55)
        p.cubicTo(3.6, 13.95, 7.4, 13, 7.4, 10.6)
        p.cubicTo(7.4, 8.9, 6.1, 8.25, 3.55, 8.25)
        p.lineTo(2.65, 8.25)
        p.lineTo(2.65, 6.3)
        p.lineTo(3.6, 6.3)
        p.cubicTo(5.95, 6.3, 6.95, 5.35, 6.95, 4)
        p.cubicTo(6.95, 1.85, 3.6, 1.25, 0.85, 3.5)
        p.closeSubpath()
    elif number == 7:
        _polygon(
            p,
            (0.25, 0.25),
            (9.75, 0.25),
            (9.75, 2),
            (4.15, 15),
            (1.5, 15),
            (7.2, 2.4),
            (0.25, 2.4),
        )
    else:
        raise ValueError(f"Unsupported EV digit {number}")
    return p


def _cursor(thirds):
    p = QPainterPath()
    x = _CENTER + thirds * _PITCH
    _polygon(
        p,
        (x, 19.5),
        (x + 2.25, 19.5),
        (x + 2.25, _BOTTOM),
        (x - 2.25, _BOTTOM),
        (x - 2.25, 19.5),
    )

    # Keep the reading and the active line in a single native cursor.
    # Suppress the sign at zero, as in the X2D II live view.
    whole, third = divmod(abs(thirds), 3)
    label = QPainterPath()
    if thirds < 0:
        label.addRect(0, 6.5, 10, 2)
    elif thirds > 0:
        _polygon(
            label,
            (4, 2.5),
            (6, 2.5),
            (6, 6.5),
            (10, 6.5),
            (10, 8.5),
            (6, 8.5),
            (6, 12.5),
            (4, 12.5),
            (4, 8.5),
            (0, 8.5),
            (0, 6.5),
            (4, 6.5),
        )
    label.addPath(_digit(whole).translated(13, 0))
    label.addRect(25.25, 12.5, 2.5, 2.5)
    label.addPath(_digit((0, 3, 7)[third]).translated(30, 0))
    p.addPath(label.translated(x - label.boundingRect().center().x(), 1.25))
    return p


def design(name, icon):
    if (icon.width, icon.height, len(icon.paths)) != (34, 160, 2):
        return None
    path = QPainterPath()
    if name == "ICO_HOSEI_BASE_3_LCD_OL":
        for thirds in range(-9, 10):
            _tick(path, thirds)
    elif name == "ICO_HOSEI_BASE_3_CENTER_LCD_OL":
        _tick(path, 0)
    elif match := _CURSOR.fullmatch(name):
        # The source scale has positive values at the top. Slot 1 is +3 EV.
        thirds = 10 - int(match[1])
        src = icon.paths[1]
        if (
            src.commands != b"\x02\x04\x04\x04\x04\x00"
            or -src.coords[3] != 90 - 7 * thirds
        ):
            return None
        path = _cursor(thirds)
    else:
        return None
    return [(1, path, 0.75)]
