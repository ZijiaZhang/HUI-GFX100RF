"""Bake text and icons for the SD dashboard and Live camera menus."""

import sys
from itertools import groupby
from pathlib import Path

from card.menu_assets import bake_menu
from glyphs import glyph
from PySide6.QtGui import QImage, QPainter
from PySide6.QtWidgets import QApplication
from skin import text

HERE = Path(__file__).resolve().parent
app = QApplication([])
assets = []
stream = bytearray()
live = "--live" in sys.argv


def encode(name, image):
    if (
        not name.startswith("D_")
        and name not in {"FOCUS", "CROP", "METER", "SINGLE", "ISO", "F", "EV", "MODE"}
    ):
        return
    image = image.convertToFormat(QImage.Format.Format_Alpha8)
    w, h, stride = image.width(), image.height(), image.bytesPerLine()
    data = bytes(image.constBits())
    pixels = b"".join(data[y * stride : y * stride + w] for y in range(h))
    assets.append((name, len(stream), w, h))
    # Menu and dashboard masks share one small decoder. Each byte stores
    # 4-bit alpha and a length from 1 to 15. For longer runs an extra
    # byte adds 0..255 to a base length of 16.
    # Live splits its masks between the application and font regions.
    # Keep the 4-bit RLE layout with four coverage
    # levels so identical edges can share runs. This affects masks only.
    if live:
        pixels = pixels.translate(bytes(5 * ((i + 42) // 85) for i in range(256)))
    else:
        pixels = pixels.translate(bytes((i + 8) // 17 for i in range(256)))
    for value, group in groupby(pixels):
        count = len(list(group))
        while count:
            n = min(count, 271)
            stream.append((value << 4) | min(n - 1, 15))
            if n >= 16:
                stream.append(n - 16)
            count -= n


def symbol(name, icon, px):
    image = QImage(px, px, QImage.Format.Format_ARGB32_Premultiplied)
    image.fill(0)
    with QPainter(image) as p:
        glyph(p, icon, px / 2, px / 2, px, "#ffffff")
    encode(name, image)


labels = {}
phrases = []
alphabet = {}


def label(name, value, px, weight=600, tracking=0, latin=True):
    if live and name in {"SENDING", "REJECTED", "BATTERY"}:
        return
    # Reuse both complete masks and lists of glyph indices.
    key = (value, px, weight, tracking, latin)
    if key in labels:
        assets.append((name, *labels[key]))
        return
    # Share a single alphabet across bilingual lists in the Live build.
    # Keep the large instrument faces, icons and tracked titles independent.
    if (
        live
        and (
            (weight == 500 and 20 <= px <= 27)
            or weight == 350
            or (weight == 600 and px in (39, 48) and not latin)
        )
        and not tracking
        and len(value) > 1
    ):
        start = len(phrases)
        for ch in value:
            letter = (ch, px, weight, latin)
            if letter not in alphabet:
                alphabet[letter] = len(alphabet)
            phrases.append(alphabet[letter] + 1)
        phrases.append(0)
        labels[key] = (start, 0, 0)
        assets.append((name, start, 0, 0))
        return
    # Keep the whole line box, so selection changes do not move the baseline.
    h = 2 * px
    image = QImage(1024, h, QImage.Format.Format_ARGB32_Premultiplied)
    image.fill(0)
    with QPainter(image) as p:
        p.setRenderHint(QPainter.RenderHint.TextAntialiasing)
        length = text(p, 4, px, value, px, "#ffffff", "l", weight, latin, tracking)
    encode(name, image.copy(0, 0, round(length) + 8, h))
    if assets and assets[-1][0] == name:
        labels[key] = assets[-1][1:]


for name, icon, size in [
    ("FOCUS", "focus", 57),
    ("CROP", "crop", 32),
    ("ND", "nd", 40),
    ("METER", "metering", 68),
    ("SINGLE", "single", 67),
    ("SD", "sd", 51),
    ("BACK", "back", 43),
    ("FILM", "film", 43),
    ("WB", "wb", 43),
    ("SIZE", "crop", 43),
    ("CHECK", "check", 41),
    ("WAIT", "more", 42),
]:
    if not live or name != "METER":  # The Live badge follows the current metering mode.
        symbol(name, icon, size)

if live:
    symbol("D_FOCUS_ZONE", "focusarea", 57)
    symbol("D_FOCUS_WIDE", "focuswide", 57)
    symbol("D_FOCUS_ALL", "focusall", 57)

label("BATTERY", "86%", 22, 500)
label("AF", "AF-S", 39, 600, -1)
label("ISO", "ISO", 31)
label("AUTO", "AUTO", 21)
label("SPEED", "500", 162, 700, -6)
label("FNUMBER", "4", 162, 700, -6)
label("F", "f/", 82, 600, -3)
label("SENSITIVITY", "80", 74, 700, -2)
label("ZERO", "0.0", 38)
label("EV", "EV", 22, 500)
label("VALUE", "13.0", 36)
label("MODE", "A", 71, 700)
label("RATIO", "4:3", 33)
label("CAPACITY", "[4621]", 55, 600, -1.5)
label("SENDING", "Waiting for confirmation", 24, 500, latin=False)
label("REJECTED", "Change not confirmed", 24, 500, latin=False)

for name, title in [("FILM", "Film Simulation"), ("WB", "White Balance"), ("SIZE", "Image Size")]:
    label("TITLE_" + name, title, 35, latin=False)

for i, word in enumerate(["PROVIA", "Velvia", "ASTIA", "Classic Chrome", "REALA ACE"]):
    label(f"FILM_{i}", word, 27, 600, 0.3, False)
    label(f"ROW_FILM_{i}", word, 32, 500, latin=False)
for i, word in enumerate(["Auto", "White priority", "Ambience priority"]):
    label(f"WB_{i}", ["AWB", "AWB W", "AWB A"][i], 34 if i == 0 else 27, 600, -1.8)
    label(f"ROW_WB_{i}", word, 32, 500, latin=False)
for i, word in enumerate(["Large", "Medium", "Small"]):
    label(f"SIZE_{i}", "LMS"[i], 32)
    label(f"ROW_SIZE_{i}", word, 32, 500, latin=False)

if not live:
    label("D_BODY", "GFX100RF", 21, 600, 1.8)
    label("D_MOD", "MOD 4", 18, 700, 0.1)
    label("D_AF", "AF", 36, 600)
label("D_WHITE_BALANCE", "WB", 33, 600)
label("D_FILM", "FILM", 26, 600, 1)
label("D_SIZE", "SIZE", 18, 600)
label("D_CARD", "SD", 20, 600, 1.2)
label("D_DASH", "—", 32, 500)
label("D_M", "M", 71, 700)
label("D_Q", "Q", 22)
label("D_EXIT", "LIVE VIEW", 18, 500, 1.1)
label("D_P", "P", 71, 700)
label("D_S", "S", 71, 700)
if live:
    from card.live.menu_icons import menu_icon

    encode("D_BACK", menu_icon("back"))
else:
    symbol("D_BACK", "back", 44)
    label("D_RETURN", "返回", 25, 500, latin=False)
    label("D_BACK_EN", "Back", 25, 500)
label("D_FILM_ZH", "胶片", 23, 500, latin=False)
label("D_SIZE_ZH", "尺寸", 18, 500, latin=False)
label("D_LIVE_ZH", "取景", 21, 500, latin=False)
label("D_LOCK_ZH", "仅测光", 21, 500, latin=False)
if not live:
    label("D_WHITE_A", "A", 35, 600)
    label("D_WB_SUB", "WB", 18, 600)
label("D_AF_BOX", "AF", 30, 700)
if live:
    label("D_MF_BOX", "MF", 30, 700)
label("D_METER", "METER ONLY", 22, 600, 1)
label("D_AUTO", "AUTO", 67, 700, -1)
label("D_DIAL_AUTO", "AUTO", 122, 700, -4)
label("D_DIAL_SS", "1/", 82, 600, -3)
label("D_DIAL_SEC", "″", 82, 600)
label("D_DIAL_ISO", "ISO", 52, 600, -1)
label("D_DIAL_EV", "EV", 52, 600, -1)
label("D_SCALE_AUTO", "AUTO", 27, 600)
label("D_SCALE_F", "f/", 28, 600, -1)
for i, word in enumerate(("Aperture", "Shutter Speed", "ISO", "Exposure Compensation")):
    if live:
        label(f"D_TITLE_{i}", word, 33, 350, latin=False)
    else:
        label(f"D_TITLE_{i}", word, 30, 500)
# Keep the digits contiguous. The renderer composes values without a font engine.
for prefix, px, chars in (
    ("BIG", 162, "0123456789.−+"),
    ("ISO", 74, "0123456789"),
    ("CELL", 38, "0123456789.−+/"),
    ("SCALE", 30, "0123456789.−+/″"),
):
    for index, char in enumerate(chars):
        label(f"D_{prefix}_{index}", char, px, 700 if prefix in ("BIG", "ISO") else 600)
label("D_CELL_AUTO", "AUTO", 32, 600, 0.6)
label("D_CELL_F", "f/", 34, 600, -1)
menu_starts = bake_menu(symbol, label, encode, live=live)
if live:
    from card.live.catalog import bake as bake_catalog
    from card.live.extra_assets import extra

    extra(label)
    bake_catalog(label, HERE / ".build" / "catalog.h")
    glyphs = len(assets)
    for i, (ch, px, weight, latin) in enumerate(alphabet):
        label(f"D_LETTER_{i}", ch, px, weight, latin=latin)
    for i, (name, start, width, height) in enumerate(assets):
        if height == 0:
            seq = phrases[start : phrases.index(0, start)]
            width = sum(assets[glyphs + x - 1][2] - 8 for x in seq)
            assets[i] = (name, start, width + 8, 0)
out = HERE / ".build" / "dashboard_assets.h"
with out.open("w", encoding="ascii", newline="\n") as dst:
    print("/* Generated by bake.py. Four-bit coverage with compact runs. */", file=dst)
    print("enum Symbol {", file=dst)
    for name, *_ in assets:
        print(f"    IMG_{name},", file=dst)
    print("};", file=dst)
    if phrases:
        print("#define HAS_PHRASES 1", file=dst)
        print("static const uint16_t phrases[] = {", file=dst)
        for i in range(0, len(phrases), 24):
            print("    " + ",".join(map(str, phrases[i : i + 24])) + ",", file=dst)
        print("};", file=dst)
    print("static const struct Mask { uint32_t start; uint16_t w, h; } masks[] = {", file=dst)
    for name, offset, w, h in assets:
        if h == 0:
            offset = f"0x{offset:x}u"  # Phrase index, exempt from RLE relocation.
        print(f"    [IMG_{name}] = {{ {offset}, {w}, {h} }},", file=dst)
    print("};\nstatic const uint8_t coverage[] = {", file=dst)
    for i in range(0, len(stream), 24):
        print("    " + ",".join(map(str, stream[i : i + 24])) + ",", file=dst)
    print("};", file=dst)
    starts = ", ".join(map(str, menu_starts))
    print(f"static const uint8_t menu_starts[] = {{ {starts} }};", file=dst)
    if live:
        from card.menu_assets import LIVE_GRID

        order = ", ".join(map(str, LIVE_GRID))
        print(f"const uint8_t main_categories[] = {{ {order} }};", file=dst)
print(f"Baked {len(assets)} text and icon masks ({len(stream)} bytes)")
