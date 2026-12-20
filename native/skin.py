"""Font selection and text placement for baked camera labels."""

from functools import lru_cache

from PySide6.QtCore import QPointF
from PySide6.QtGui import QColor, QFontMetricsF
from hui_font import menu_font, validate_text

WHITE = "#fafafa"


@lru_cache(maxsize=256)
def font(px, weight=500, latin=False, tracking=0):
    return menu_font(px, weight, tracking)


def text(
    p, x, y, value, px=28, color=WHITE, align="c", weight=500, latin=False, tracking=0, maxw=0
):
    value = str(value)
    validate_text(value)
    f = font(px, weight, latin, tracking)
    metrics = QFontMetricsF(f)
    w = metrics.horizontalAdvance(value)
    if maxw and w > maxw:
        f = font(max(10, int(px * maxw / w)), weight, latin, tracking)
        metrics = QFontMetricsF(f)
        w = metrics.horizontalAdvance(value)
    p.setFont(f)
    p.setPen(QColor(color))
    pos = x - {"l": 0, "r": w, "c": w / 2}[align]
    p.drawText(QPointF(pos, y + (metrics.ascent() - metrics.descent()) / 2), value)
    return w
