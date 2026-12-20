"""Line art for the Live LCD menu, centred on the existing touch targets."""

from PySide6.QtCore import QPointF, QRectF, Qt
from PySide6.QtGui import QColor, QImage, QPainter, QPainterPath, QPen
from skin import text

PREF_ICONS = (
    "touch", "overlays", "profiles", "level", "transitions", "about",
    "sound", "controls", "dials", "photo_lock", "control_lock", "user", "save", "connection",
)


def menu_icon(name):
    size = 54 if name in PREF_ICONS else 44 if name == "back" else 88
    image = QImage(size, size, QImage.Format.Format_ARGB32_Premultiplied)
    image.fill(0)
    with QPainter(image) as p:
        p.translate(size / 2, size / 2)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        pen = QPen(QColor("white"), 2.7)
        pen.setCapStyle(Qt.PenCapStyle.RoundCap)
        pen.setJoinStyle(Qt.PenJoinStyle.RoundJoin)
        p.setPen(pen)

        def line(start, *points):
            path = QPainterPath(QPointF(*start))
            for x, y in points:
                path.lineTo(x, y)
            p.drawPath(path)

        def box(x, y, w, h):
            p.drawRoundedRect(QRectF(x, y, w, h), 2, 2)

        def circle(x, y, radius):
            p.drawEllipse(QPointF(x, y), radius, radius)

        if name == "back":
            pen.setWidthF(3.8)
            pen.setCapStyle(Qt.PenCapStyle.FlatCap)
            pen.setJoinStyle(Qt.PenJoinStyle.MiterJoin)
            p.setPen(pen)
            line((10, -19), (-9, 0), (10, 19))
        elif name == "touch":
            hand = QPainterPath(QPointF(-10, 23))
            hand.quadTo(-15, 19, -22, 5)
            hand.cubicTo(-25, 0, -19, -4, -16, 0)
            hand.lineTo(-11, 8)
            hand.lineTo(-11, -20)
            hand.cubicTo(-11, -26, -3, -26, -3, -20)
            for x, y in ((-3, -6), (5, -3), (13, 0)):
                hand.lineTo(x, 3)
                hand.moveTo(x, y)
                hand.cubicTo(x, y - 5, x + 8, y - 5, x + 8, y)
            hand.lineTo(21, 15)
            hand.quadTo(21, 19, 17, 23)
            hand.lineTo(-10, 23)
            p.drawPath(hand)
        elif name == "profiles":
            circle(0, -13, 11)
            bust = QPainterPath(QPointF(-22, 23))
            bust.cubicTo(-20, 10, -16, 4, -7, 4)
            bust.lineTo(7, 4)
            bust.cubicTo(16, 4, 20, 10, 22, 23)
            bust.closeSubpath()
            p.drawPath(bust)
        elif name == "level":
            box(-25, -15, 50, 30)
            for x in (-16, 16):
                line((x, -15), (x, 15))
            p.drawArc(QRectF(-8, -23, 16, 16), 0, -180 * 16)
        elif name == "overlays":
            for side in (-1, 1):
                line((-25, 10 * side), (25, 10 * side))
                line((12 * side, -20), (12 * side, 20))
        elif name == "transitions":
            box(-15, -11, 38, 32)
            line((-23, 13), (-23, -20), (14, -20))
        elif name == "about":
            circle(0, 0, 23)
            p.setBrush(QColor("white"))
            circle(0, -11, 1.2)
            line((-4, -3), (0, -3), (0, 12))
            line((-5, 12), (5, 12))
        elif name == "sound":
            line((-23, -8), (-13, -8), (0, -20), (0, 20), (-13, 8), (-23, 8), (-23, -8))
            for r in (13, 22):
                p.drawArc(QRectF(-r, -r, r * 2, r * 2), -44 * 16, 88 * 16)
        elif name == "controls":
            for x, y in ((-11, -11), (11, -11), (-11, 11), (11, 11)):
                circle(x, y, 8)
            p.setBrush(QColor("white"))
            circle(11, -11, 3)
        elif name == "dials":
            circle(0, 0, 22)
            for _ in range(12):
                line((0, -22), (0, -17))
                p.rotate(30)
            line((0, 0), (9, -9))
            circle(0, 0, 2)
        elif name in ("photo_lock", "control_lock"):
            box(-19, -6, 38, 28)
            p.drawArc(QRectF(-11, -23, 22, 22), 0, 180 * 16)
            for x in (-11, 11):
                line((x, -12), (x, -6))
            if name == "photo_lock":
                circle(0, 8, 7)
            else:
                for x in (-7, 7):
                    circle(x, 8, 3)
        elif name == "user":
            for x, y in ((4, -16), (-8, 0), (11, 16)):
                line((-22, y), (x - 5, y))
                circle(x, y, 5)
                line((x + 5, y), (22, y))
        elif name == "save":
            line((-17, 23), (-17, -13), (-7, -23), (17, -23), (17, 23), (-17, 23))
            for x in (-5, 0, 5, 10):
                line((x, -17), (x, -9))
            line((-10, 14), (10, 14))
        elif name == "connection":
            for r in (11, 21, 31):
                p.drawArc(QRectF(-r, 15 - r, 2 * r, 2 * r), 42 * 16, 96 * 16)
            p.setBrush(QColor("white"))
            circle(0, 15, 2)
        elif name == "exposure":
            line((-32, 32), (32, -32))
            line((-37, -25), (-13, -25))
            line((-25, -37), (-25, -13))
            line((12, 25), (36, 25))
        elif name == "focus":
            for _ in range(4):
                line((-19, -36), (-36, -36), (-36, -19))
                p.rotate(90)
        elif name == "quality":
            line((-32, -40), (5, -40), (32, -11), (32, 40), (-32, 40), (-32, -40))
            line((5, -40), (5, -11), (32, -11))
            text(p, 0, 20, "R+H", 24, weight=600)
        elif name == "color":
            # Three equal rings share the centre of the optical triangle.
            circle(0, -17, 22)
            circle(-17, 13, 22)
            circle(17, 13, 22)
        elif name == "power":
            p.drawArc(QRectF(-35, -29, 70, 70), 119 * 16, 302 * 16)
            line((0, -40), (0, 4))
        elif name == "timer":
            circle(0, 6, 33)
            line((-11, -39), (11, -39))
            line((0, -39), (0, -27))
            line((24, -18), (31, -25))
            line((0, 6), (14, -11))
            circle(0, 6, 2)
        elif name == "flash":
            line(
                (-11, -41),
                (11, -41),
                (0, -15),
                (26, -15),
                (-16, 41),
                (-5, 0),
                (-27, 0),
                (-11, -41),
            )
        elif name == "buttons":
            for x, y in ((5, -26), (-14, 0), (16, 26)):
                line((-39, y), (x - 8, y))
                circle(x, y, 8)
                line((x + 8, y), (39, y))
        elif name == "display":
            box(-40, -32, 80, 64)
            box(-25.5, -18, 51, 35)
        elif name == "general":
            line(
                (0, -41), (36, -20), (36, 20), (0, 41), (-36, 20), (-36, -20), (0, -41)
            )
            circle(0, 0, 16.5)
        else:
            raise ValueError(f"Unknown menu icon {name}")
    return image


def film_cartridge():
    """One outline shared by every stock. Leave room for the code and band."""
    image = QImage(72, 64, QImage.Format.Format_ARGB32_Premultiplied)
    image.fill(0)
    with QPainter(image) as p:
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        pen = QPen(QColor("white"), 2.2)
        pen.setJoinStyle(Qt.PenJoinStyle.RoundJoin)
        p.setPen(pen)
        # Spool, rolled lip, case, and a short leader with two sprocket holes.
        p.drawRoundedRect(QRectF(19, 3, 18, 6), 1.6, 1.6)
        p.drawRoundedRect(QRectF(4, 9, 48, 51), 4, 4)
        p.drawLine(4, 15, 52, 15)
        p.drawLine(4, 54, 52, 54)
        path = QPainterPath(QPointF(52, 17))
        path.lineTo(66, 17)
        path.quadTo(68, 17, 68, 19)
        path.lineTo(68, 49)
        path.quadTo(68, 51, 66, 51)
        path.lineTo(52, 51)
        p.drawPath(path)
        for y in (21, 43):
            p.fillRect(57, y, 6, 4, QColor("white"))
    return image
