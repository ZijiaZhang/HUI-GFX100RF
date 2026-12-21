"""Monochrome viewfinder and menu symbols for the GFX100RF LCD.

The artwork uses a 64-unit optical grid. All letterforms are paths, so the
small status symbols also render consistently without a particular system font.
"""
from functools import lru_cache

from PySide6.QtCore import QByteArray, QRectF
from PySide6.QtGui import QColor, QPainter
from PySide6.QtSvg import QSvgRenderer


def _line(path):
    return f'<path d="{path}"/>'


def _fill(path):
    return f'<path d="{path}" fill="INK" stroke="none" fill-rule="evenodd"/>'


def _dot(x=32, y=32, r=4):
    return f'<circle cx="{x}" cy="{y}" r="{r}" stroke="none" fill="INK"/>'


def _ring(x=32, y=32, r=25):
    return f'<circle cx="{x}" cy="{y}" r="{r}"/>'


def _rect(x, y, w, h, radius=2):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{radius}"/>'


def _repeat(n, element, offset=0):
    return "".join(f'<g transform="rotate({offset + i * 360 / n:g} 32 32)">{element}</g>'
                   for i in range(n))


def _rotate(deg, element):
    return f'<g transform="rotate({deg} 32 32)">{element}</g>'


# Twelve main menu symbols.
_FRAME = _rect(5, 12, 54, 40, 3)
_AF_CORNERS = _line("M6 23V11H19 M45 11H58V23 M58 41V53H45 M19 53H6V41")
_SD = _line("M14 59V5H40L51 16V57Q51 59 49 59Z M14 22H51")
_RAW = _line("M12 39V25H17A4 4 0 0 1 17 33H12 M16 33L22 39 "
             "M25 39L30 25H31L36 39 M27 34H34 "
             "M38 25L41 39L45 28L49 39L52 25")
_SUN = _ring(r=12) + _repeat(8, _line("M32 5V13"))
_FOCUS = _AF_CORNERS + _rect(22, 22, 20, 20, 1)
_GEAR = _line("M27 5H37L38.4 11.5Q40.6 12.2 42.2 13.2L48 9.6L54.4 16L50.8 21.8"
              "Q51.8 23.4 52.5 25.6L59 27V37L52.5 38.4Q51.8 40.6 50.8 42.2"
              "L54.4 48L48 54.4L42.2 50.8Q40.6 51.8 38.4 52.5L37 59H27"
              "L25.6 52.5Q23.4 51.8 21.8 50.8L16 54.4L9.6 48L13.2 42.2"
              "Q12.2 40.6 11.5 38.4L5 37V27L11.5 25.6Q12.2 23.4 13.2 21.8"
              "L9.6 16L16 9.6L21.8 13.2Q23.4 12.2 25.6 11.5Z") + _ring(r=10)
_MENU = {
    "exposure": _rect(8, 8, 48, 48, 3) + _line(
        "M9 55L55 9 M15 22H29M22 15V29 M35 43H49"),
    "focus": _FOCUS,
    "quality": _FRAME + _RAW,
    "crop": _line("M5 16H48V59 M16 5V48H59 M48 16L58 6"),
    "film": _rect(6, 10, 21, 44, 2) + _line(
        "M12 10V5H21V10 M6 16H27 M6 48H27 M27 15H58V35"
        "Q52 35 52 42V49H27 M34 26V38H45V26Z") + _fill(
        "M31 19H35V22H31Z M40 19H44V22H40Z M49 19H53V22H49Z "
        "M31 42H35V45H31Z M40 42H44V45H40Z"),
    "display": _FRAME + _line(
        "M13 32Q32 11 51 32Q32 53 13 32Z") + _ring(r=6),
    "power": _line("M21 11A24 24 0 1 0 43 11 M32 5V32"),
    "storage": _SD + _line(
        "M21 11V17 M27 11V17 M33 11V17 M39 11V17 M21 32H44 M21 40H38"),
    "nd": _ring(r=24) + _line(
        "M16 41V23L29 41V23 M36 41V23H41A9 9 0 0 1 41 41Z "
        "M49 10Q56 15 59 25 M5 39Q8 49 15 54"),
    "wireless": _line(
        "M5 22C20 7 44 7 59 22 M12 30C23 19 41 19 52 30 "
        "M19 38C26 31 38 31 45 38") + _dot(32, 47, 4.5),
    "buttons": _line("M5 15H29 M41 15H59 M5 32H16 M28 32H59 "
                     "M5 49H36 M48 49H59") + _ring(35, 15, 6) + _ring(22, 32, 6) + _ring(42, 49, 6),
    "general": _GEAR,
}

# Capture mode, metering, focus and lens controls.
_TIMER = (_ring(32, 35, 22) + _line("M25 5H39 M32 5V13 M48 20L53 15 "
                                    "M32 35L41 24") + _dot(32, 35, 3))
_BURST = _rect(5, 20, 43, 34, 2) + _line("M11 14H54V48 M17 8H60V42")
_APERTURE = _ring() + _repeat(6, _line("M32 7L42 32"))
_METER = (_FRAME + _line("M24 21A14 14 0 0 0 24 43 M40 21A14 14 0 0 1 40 43")
          + _dot(r=5.5))
_FACE = (_AF_CORNERS + _line("M20 30V27C20 10 44 10 44 27V30"
                             "C44 38 38 46 32 46S20 38 20 30Z"
                             "M10 53Q16 48 24 46 M40 46Q48 48 54 53"))
_CAMERA = {
    "metering": _METER,
    "spot": _FRAME + _dot(r=6.5),
    "center": _FRAME + _ring(r=13),
    "drive": _BURST,
    "timer": _TIMER,
    "interval": _TIMER + _line("M32 35H21"),
    "single": _FRAME,
    "burst": _BURST,
    "face": _FACE,
    "grid": _FRAME + _line("M23 12V52 M41 12V52 M5 25H59 M5 39H59"),
    "focusarea": _AF_CORNERS + "".join(
        _dot(x, y, 2.4) for y in (23, 32, 41) for x in (20, 32, 44)),
    "focuswide": _AF_CORNERS + _rect(25, 25, 14, 14, 1) + _line(
        "M18 26L12 32L18 38 M46 26L52 32L46 38"),
    "focusall": _AF_CORNERS + "".join(
        _dot(x, y, 2.2) for y in (23, 32, 41) for x in (14, 23, 32, 41, 50)),
    "crosshair": _ring(r=18) + _line("M32 6V21 M32 43V58 M6 32H21 M43 32H58"),
    "flash": _line("M35 4L13 36H30L26 60L51 25H34L42 4Z"),
    "histogram": _line("M5 8V54H60") + _fill(
        "M11 49V38H16V31H22V18H28V11H34V22H39V35H44V27H50V42H56V49Z"),
    "battery": _rect(4, 17, 49, 30, 3) + _fill(
        "M57 25H61V39H57Z M9 22H19V42H9Z M23 22H33V42H23Z M37 22H47V42H37Z"),
    "shutter": _APERTURE,
    "iso": _line("M12 20V44 M34 23C30 18 19 18 19 26C19 33 34 31 34 38"
                 "C34 46 23 46 18 41") + _rect(40, 20, 14, 24, 7),
    "autoiso": _AF_CORNERS + _line("M21 45L31 19H33L43 45 M25 36H39"),
    "raw": _RAW,
    "jpeg": _line("M17 20V38C17 47 5 47 5 38 M25 44V20H31A7 7 0 0 1 31 34H25 "
                  "M58 26C58 17 43 17 43 27V37C43 47 58 47 58 38V33H52"),
    "af": _line("M10 46L20 18H22L32 46 M14 37H28 M39 46V18H55 M39 31H52"),
    "mf": _line("M9 46V18L20 36L31 18V46 M39 46V18H55 M39 31H52"),
    "sd": _SD + _line("M30 31C28 27 20 28 20 33S30 36 30 41S22 47 19 43 "
                      "M35 46V29H39Q46 29 46 37Q46 46 39 46Z"),
    "dial": _ring(r=23) + _repeat(12, _line("M32 9V15")) + _dot(r=6),
    "zoom": _ring(27, 27, 19) + _line("M41 41L57 57 M18 27H36 M27 18V36"),
    "level": _line("M4 32H20 M44 32H60 M17 19H47 M17 45H47") + _ring(r=7),
}

# Color temperature presets.
_LIGHT = {
    "wb": _line("M5 20L11 44H13L19 26L25 44H27L33 20 M40 44V20H49"
                "A6 6 0 0 1 49 32H40 M49 32H51A6 6 0 0 1 51 44H40"),
    "sun": _SUN,
    "cloud": _line("M16 49A11 11 0 1 1 17 27A16 16 0 0 1 48 30"
                   "A10 10 0 1 1 49 49Z"),
    "bulb": _line("M25 42C25 34 17 33 17 22A15 15 0 1 1 47 22"
                  "C47 33 39 34 39 42Z M25 49H39 M29 56H35 "
                  "M32 42V30L26 24 M32 30L38 24"),
    "fluorescent": _rect(5, 24, 54, 16, 4) + _line(
        "M12 24V40 M52 24V40 M21 16L18 11 M32 15V8 M43 16L46 11 "
        "M21 48L18 53 M32 49V56 M43 48L46 53"),
    "shade": _line("M4 31L24 11L44 31 M11 24V53H37V24 M43 39L51 31 "
                   "M43 49L58 34 M49 53L59 43"),
    "kelvin": _line("M15 12V52 M41 12L15 36 M26 26L44 52") + _ring(51, 15, 5),
    "dropper": _line("M30 20L44 34 M34 24L46 12C51 7 58 14 53 19L40 31 "
                     "M31 26L11 46L8 56L18 53L38 33 M16 41L23 48"),
}

_RIGHT = _line("M23 12L43 32L23 52")
_PLUS = _line("M11 32H53 M32 11V53")
_NAV = {
    "back": _line("M55 32H9 M28 13L9 32L28 51"),
    "left": _rotate(180, _RIGHT),
    "right": _RIGHT,
    "up": _rotate(-90, _RIGHT),
    "down": _rotate(90, _RIGHT),
    "check": _line("M8 32L25 48L56 15"),
    "play": _line("M16 9L55 32L16 55Z"),
    "trash": _line("M9 15H55 M15 15L18 56H46L49 15 M23 15V7H41V15 "
                   "M26 25V46 M38 25V46"),
    "menu": _line("M8 14H56 M8 32H56 M8 50H56"),
    "info": _ring() + _dot(32, 19, 2.8) + _line("M28 29H32V45 M27 45H37"),
    "plus": _PLUS,
    "minus": _line("M11 32H53"),
    "close": _rotate(45, _line("M5 32H59 M32 5V59")),
    "lock": _rect(13, 27, 38, 29, 3) + _line(
        "M20 27V19A12 12 0 1 1 44 19V27 M32 40V46") + _dot(32, 39, 3),
    "more": _dot(12) + _dot(32) + _dot(52),
    "star": _line("M32 5L40 22L59 25L45 38L49 57L32 48L15 57L19 38L5 25L24 22Z"),
}

_SYMBOLS = {**_MENU, **_CAMERA, **_LIGHT, **_NAV}
_ALIASES = {
    "selftimer": "timer", "aperture": "shutter", "magnify": "zoom",
    "chevron": "right", "wifi": "wireless", "ok": "check", "settings": "general",
    "delete": "trash", "meter": "metering", "focus_area": "focusarea",
    "white_balance": "wb", "jpg": "jpeg", "playback": "play",
}


@lru_cache(maxsize=192)
def _renderer(name: str, ink: str, width: float) -> QSvgRenderer:
    body = _SYMBOLS.get(name, _NAV["more"]).replace("INK", ink)
    source = (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">'
        f'<g stroke="{ink}" stroke-width="{width}" fill="none" '
        f'stroke-linecap="round" stroke-linejoin="round">{body}</g></svg>'
    )
    return QSvgRenderer(QByteArray(source.encode("ascii")))


def glyph(p: QPainter, name: str, cx: float, cy: float, size: float,
          color: str | QColor = "#ffffff") -> None:
    """Draw a square symbol centred at (cx, cy), preserving the painter state."""
    if size <= 0:
        return
    ink = QColor(color)
    if not ink.isValid() or ink.alpha() == 0:
        return
    # A slightly heavier stroke keeps tiny status symbols legible.
    width = 2.35 if size >= 54 else 2.9 if size >= 36 else 3.5 if size >= 25 else 4.2
    name = name.lower()
    svg = _renderer(_ALIASES.get(name, name), ink.name(), width)
    p.save()
    try:
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        p.setOpacity(p.opacity() * ink.alphaF())
        svg.render(p, QRectF(cx - size / 2, cy - size / 2, size, size))
    finally:
        p.restore()
