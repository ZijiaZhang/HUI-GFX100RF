"""White vector symbols in the order of the three focus pickers."""

from PySide6.QtCore import QPointF, QRectF, Qt
from PySide6.QtGui import QColor, QImage, QPainter, QPainterPath, QPen

SIZE = 92
STROKE = 4


def _line(path, *points):
    path.moveTo(*points[0])
    for point in points[1:]:
        path.lineTo(*point)


def _frame(path):
    for x, dx in ((10, 16), (82, -16)):
        for y, dy in ((16, 14), (76, -14)):
            _line(path, (x + dx, y), (x, y), (x, y + dy))


def _area(mode):
    line, fill = QPainterPath(), QPainterPath()
    _frame(line)
    if mode == "point":
        line.addRoundedRect(QRectF(33, 33, 26, 26), 2, 2)
    elif mode == "tracking":
        line.addRoundedRect(QRectF(36, 36, 20, 20), 2, 2)
        _line(line, (24, 38), (16, 46), (24, 54))
        _line(line, (68, 38), (76, 46), (68, 54))
    else:
        columns = 3 if mode == "zone" else 5
        for i in range(columns):
            x = 46 + (i - columns // 2) * 14
            for y in (32, 46, 60):
                fill.addRoundedRect(QRectF(x - 3, y - 3, 6, 6), 1, 1)
    return line, fill


def _face():
    line, fill = QPainterPath(), QPainterPath()
    _frame(line)
    line.moveTo(25, 43)
    line.cubicTo(25, 13, 67, 13, 67, 43)
    line.cubicTo(67, 58, 56, 72, 46, 72)
    line.cubicTo(36, 72, 25, 58, 25, 43)
    for x in (37, 55):
        _line(line, (x, 41), (x, 45))
    line.moveTo(40, 56)
    line.quadTo(46, 60, 52, 56)
    return line, fill


def _eye(letter):
    line, fill = QPainterPath(), QPainterPath()
    line.moveTo(16, 34)
    line.cubicTo(33, 11, 59, 11, 76, 34)
    line.cubicTo(59, 57, 33, 57, 16, 34)
    line.addEllipse(QPointF(46, 34), 9, 9)
    fill.addEllipse(QPointF(46, 34), 3, 3)
    # Draw the three marks on the same baseline without a font dependency.
    if letter == "A":
        _line(line, (38, 79), (45, 62), (47, 62), (54, 79))
        _line(line, (41, 73), (51, 73))
    elif letter == "R":
        _line(line, (40, 79), (40, 62), (48, 62))
        line.cubicTo(55, 62, 55, 72, 48, 72)
        line.lineTo(40, 72)
        _line(line, (47, 72), (53, 79))
    else:
        _line(line, (41, 62), (41, 79), (52, 79))
    return line, fill


def _off():
    line = QPainterPath()
    line.addRoundedRect(QRectF(17, 34, 14, 24), 6, 6)
    for x in (40, 62):
        _line(line, (x, 58), (x, 34), (x + 13, 34))
        _line(line, (x, 45), (x + 10, 45))
    return line, QPainterPath()


def _cat():
    line, fill = QPainterPath(), QPainterPath()
    _line(line, (16, 46), (16, 15), (33, 27))
    line.quadTo(46, 23, 59, 27)
    line.lineTo(76, 15)
    line.lineTo(76, 46)
    line.cubicTo(76, 66, 62, 76, 46, 76)
    line.cubicTo(30, 76, 16, 66, 16, 46)
    for x, dx in ((25, -16), (67, 16)):
        _line(line, (x, 53), (x + dx, 50))
        _line(line, (x, 60), (x + dx, 65))
    for x in (34, 58):
        fill.addEllipse(QPointF(x, 45), 3, 4)
    _line(fill, (40, 54), (52, 54), (46, 61))
    fill.closeSubpath()
    return line, fill


def _bird():
    line, fill = QPainterPath(), QPainterPath()
    line.moveTo(10, 68)
    line.cubicTo(32, 52, 33, 17, 56, 17)
    line.quadTo(68, 17, 72, 29)
    line.lineTo(83, 35)
    line.lineTo(70, 39)
    line.cubicTo(69, 61, 54, 71, 32, 66)
    line.closeSubpath()
    line.moveTo(33, 54)
    line.quadTo(49, 56, 55, 41)
    _line(line, (43, 68), (39, 77), (50, 77))
    fill.addEllipse(QPointF(59, 30), 3, 3)
    return line, fill


def _car():
    line, fill = QPainterPath(), QPainterPath()
    line.moveTo(19, 38)
    line.lineTo(25, 22)
    line.quadTo(26, 18, 32, 18)
    line.lineTo(60, 18)
    line.quadTo(66, 18, 67, 22)
    line.lineTo(73, 38)
    line.closeSubpath()
    _line(line, (19, 38), (12, 47), (12, 65), (80, 65), (80, 47), (73, 38))
    _line(line, (39, 55), (53, 55))
    for x, sign in ((19, 1), (73, -1)):
        _line(line, (x, 38), (x - 6 * sign, 34), (x - 10 * sign, 34))
        _line(line, (x + 3 * sign, 49), (x + 11 * sign, 51))
        fill.addRoundedRect(QRectF(x - 6, 65, 12, 10), 2, 2)
    return line, fill


def _motorcycle():
    line = QPainterPath()
    for x in (22, 70):
        line.addEllipse(QPointF(x, 59), 13, 13)
    _line(line, (22, 59), (43, 59), (57, 38), (46, 33), (35, 40), (23, 40))
    _line(line, (35, 40), (43, 59))
    _line(line, (70, 59), (51, 20), (42, 20))
    _line(line, (56, 29), (65, 29))
    _line(line, (23, 40), (16, 33), (10, 33))
    return line, QPainterPath()


def _plane():
    line = QPainterPath()
    line.moveTo(40, 30)
    line.cubicTo(40, 2, 52, 2, 52, 30)
    for point in (
        (82, 48),
        (82, 56),
        (52, 47),
        (51, 66),
        (62, 74),
        (62, 81),
        (46, 76),
        (30, 81),
        (30, 74),
        (41, 66),
        (40, 47),
        (10, 56),
        (10, 48),
    ):
        line.lineTo(*point)
    line.closeSubpath()
    return line, QPainterPath()


def _train():
    line, fill = QPainterPath(), QPainterPath()
    line.addRoundedRect(QRectF(19, 11, 54, 56), 11, 11)
    _line(line, (39, 20), (53, 20))
    line.addRoundedRect(QRectF(27, 29, 38, 17), 2, 2)
    for x in (32, 60):
        fill.addEllipse(QPointF(x, 56), 3, 3)
    _line(line, (30, 67), (19, 81))
    _line(line, (62, 67), (73, 81))
    _line(line, (24, 76), (68, 76))
    return line, fill


def bake_focus_icons(encode):
    icons = (
        _area("point"),
        _area("zone"),
        _area("tracking"),
        _area("all"),
        _face(),
        _eye("A"),
        _eye("R"),
        _eye("L"),
        _off(),
        _cat(),
        _bird(),
        _car(),
        _motorcycle(),
        _plane(),
        _train(),
        _off(),
    )
    white = QColor("white")
    pen = QPen(white, STROKE)
    pen.setCapStyle(Qt.PenCapStyle.RoundCap)
    pen.setJoinStyle(Qt.PenJoinStyle.RoundJoin)
    for i, (line, fill) in enumerate(icons):
        image = QImage(SIZE, SIZE, QImage.Format.Format_ARGB32_Premultiplied)
        image.fill(0)
        with QPainter(image) as painter:
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setPen(pen)
            painter.drawPath(line)
            painter.fillPath(fill, white)
        encode(f"D_AF_ICON_{i}", image)
