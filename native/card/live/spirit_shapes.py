"""Build two native level gauges and their moving indicators as GVFF paths."""

import struct

from design import disc
from ffvg import BASE, decode
from PySide6.QtGui import QPainterPath, QTransform


def ring(x, y, r, pen):
    # GVFF fills nested Qt subtraction contours as solid shapes. Each half
    # here is one simple contour, with a return arc along the inside edge.
    p = QPainterPath()
    inner = r - pen
    for start in (0, 180):
        side = 1 if start == 0 else -1
        p.moveTo(x + side * r, y)
        p.arcTo(x - r, y - r, 2 * r, 2 * r, start, 180)
        p.lineTo(x - side * inner, y)
        p.arcTo(x - inner, y - inner, 2 * inner, 2 * inner, start + 180, -180)
        p.closeSubpath()
    return p


def guide(custom):
    # The rails belong to each native level symbol so the original thirds
    # grid can remain visible independently of the two gauges.
    p = QPainterPath()
    for x in (316, 540):
        p.addRect(x, 564, 168, 2)
    for y in (210, 413):
        p.addRect(934, y, 2, 147)
    p.addPath(ring(512, 565, 28, 2.3))
    p.addPath(ring(935, 385, 28, 2.3))
    if custom:
        p.addPath(ring(51, 87, 14, 2.5))
        # Shoulders and baseline share an edge, leaving the torso open.
        p.moveTo(22, 123)
        p.cubicTo(22, 96, 80, 96, 80, 123)
        p.lineTo(77, 123)
        p.cubicTo(77, 99.5, 25, 99.5, 25, 123)
        p.closeSubpath()
        p.addRect(22, 123, 58, 2.5)
    else:
        for y in (79, 124):
            p.addRect(19, y, 64, 2.5)
        for x in (23, 76):
            p.addRect(x, 81.5, 2.5, 42.5)
        # Three empty cells, as in the Default calibration symbol.
        for y in (95, 108):
            p.addRect(31, y, 40, 2)
        for x in (31, 44, 56, 69):
            p.addRect(x, 97, 2, 11)
    return p


def bake_spirit(stock, output, replace, check_record):
    rows = []
    # The original objects retain their own layout extents. Normalize the
    # shapes locally. The two 36 x 36 discs share a monochrome template.
    for j, code in enumerate((0x779, 0x605, 0x49D, 0x59F, 0x98, 0x59F)):
        icon = decode(stock, BASE + code)
        if j < 2:
            path = QTransform.fromScale(icon.width / 972, icon.height / 600).map(
                guide(j == 1)
            )
            stroke = 0.0
        else:
            path = QTransform.fromScale(icon.width / 46, icon.height / 46).map(
                disc(23, 23, 21)
            )
            stroke = 0.42
        raw = replace(stock, icon, [(1, path, stroke)])
        check_record(raw, icon, {1})
        words = struct.unpack(f"<{len(raw) // 4}I", raw)
        rows.append(f"static const uint32_t spirit_{j}[]={{")
        rows.append(",".join(hex(v) for v in words) + "};")
    rows.append("static const uint32_t *const spirit_paths[]={")
    rows.append(",".join(f"spirit_{i}" for i in range(6)) + "};")
    output.write_text("\n".join(rows) + "\n", encoding="ascii")
