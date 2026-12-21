"""SD menu labels in touch order. Each pair shares the same camera setting."""

from PySide6.QtCore import QRectF, Qt
from PySide6.QtGui import (
    QColor,
    QFontMetrics,
    QFontMetricsF,
    QImage,
    QPainter,
    QPainterPath,
    QPen,
)
from skin import font

PAGES = (
    (
        "exposure", ("曝光", "Exposure"),
        (("光圈", "Aperture"), ("快门", "Shutter Speed"), ("ISO", "ISO"),
         ("曝光补偿", "Exposure Comp.")),
    ),
    (
        "focus", ("对焦", "Focus"),
        (("对焦区域", "Focus Point"), ("人脸与眼睛", "Face/Eye AF"), ("主体识别", "Subject Detection")),
    ),
    (
        "quality", ("画质", "Quality"),
        (("图像质量", "Image Quality"), ("图像尺寸", "Image Size"), ("高 ISO 降噪", "High ISO NR")),
    ),
    ("wb", ("白平衡", "White Balance"), (("白平衡", "White Balance"),)),
    (
        "film", ("胶片模拟", "Film Simulation"),
        (("胶片模拟", "Film Simulation"), ("色彩", "Color"), ("锐度", "Sharpness")),
    ),
    (
        "histogram", ("色调", "Tone"),
        (("动态范围", "Dynamic Range"), ("高光色调", "Highlights"), ("阴影色调", "Shadows")),
    ),
    ("timer", ("自拍", "Self-Timer"), (("自拍定时器", "Self-Timer"),)),
    ("flash", ("闪光灯", "Flash"), (("闪光灯功能", "Flash Mode"),)),
    ("buttons", ("自定义", "Custom"), (("选择自定义设置", "Custom Preset"),)),
    ("display", ("显示", "Display"), (("MOD 标记", "MOD Badge"),)),
    (
        "general", ("通用", "General"),
        (("转场动画", "Transitions"), ("原厂主菜单", "Camera Menu"), ("固件", "Firmware")),
    ),
)
CONTROL = ("控制屏", "Control Screen")
# Live retains the original Q row order. The grid, touch targets and dial
# cursor use this smaller list of one-based category IDs.
LIVE_GRID = (1, 2, 3, 4, 8, 10, 5, 7, 11)
LIVE_NAMES = {4: ("色彩", "Color"), 5: ("电源", "Power")}


def _tile(name, px, encode, controls=False):
    """The grid opens the menu. A miniature control screen returns to the dials."""
    image = QImage(px, px, QImage.Format.Format_ARGB32_Premultiplied)
    image.fill(0)
    with QPainter(image) as p:
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        p.scale(px / 64, px / 64)
        pen = QPen(QColor("white"), 2.35 if controls else 3)
        pen.setCapStyle(Qt.PenCapStyle.RoundCap)
        p.setPen(pen)
        if controls:
            p.drawRoundedRect(QRectF(5, 10, 54, 44), 3, 3)
            p.drawLine(5, 20, 59, 20)
            p.drawLine(5, 44, 59, 44)
            p.drawLine(22, 10, 22, 20)
            p.drawLine(42, 10, 42, 20)
            p.drawLine(32, 44, 32, 54)
            p.drawEllipse(QRectF(15, 26, 12, 12))
            p.drawLine(37, 29, 49, 29)
            p.drawLine(37, 35, 45, 35)
        else:
            for x in (6, 37):
                for y in (6, 37):
                    p.drawRoundedRect(QRectF(x, y, 21, 21), 2, 2)
    encode(name, image)


def _switch(name, enabled, encode):
    image = QImage(76, 40, QImage.Format.Format_ARGB32_Premultiplied)
    image.fill(0)
    with QPainter(image) as p:
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        body = QPainterPath()
        body.addRoundedRect(QRectF(1, 1, 74, 38), 19, 19)
        body.addEllipse(QRectF(42 if enabled else 6, 6, 28, 28))
        p.fillPath(body, QColor("white"))
    encode(name, image)


def _menu_size(captions):
    # Use the renderer's per-glyph advances and padding.
    for px in range(33, 23, -1):
        metrics = QFontMetricsF(font(px, 350))
        widths = (
            sum(round(metrics.horizontalAdvance(ch)) for ch in s)
            for pair in captions for s in pair
        )
        if max(widths) + 8 <= 224:
            return px
    raise ValueError("Menu captions exceed the 224 px text area")


def bake_menu(symbol, label, encode, *, live=False):
    captions = (
        ("D_MENU", ("菜单", "MENU"), 32),
        ("D_MAIN", ("主菜单", "Main Menu"), 24),
        ("D_TIP", ("点按进入原厂选项", "Tap for options"), 22),
        ("D_FACTORY", ("取景时按 MENU/OK", "MENU/OK in live view"), 24),
        ("D_ON", ("开", "On"), 24),
        ("D_OFF", ("关", "Off"), 24),
    )
    metrics = QFontMetrics(font(30))
    texts = [CONTROL[0], *(word[0] for _, title, rows in PAGES for word in (title, *rows))]
    texts.extend(word[0] for _, word, _ in captions)
    missing = sorted({ch for text in texts for ch in text if not metrics.inFontUcs4(ord(ch))})
    if missing:
        raise RuntimeError("Missing font support for " + "".join(missing))
    for name, (zh, en), px in captions:
        if live and name != "D_MENU":
            continue
        label(name, zh, px, 600 if px >= 32 else 500, latin=False)
        label(name + "_EN", en, px, 600 if px >= 32 else 500)
    label("D_VERSION", "GFX100RF  1.14", 24, 500, latin=False)
    if live:
        label("D_PERCENT", "%", 27, 500, latin=False)
        label("D_AGE", "电池老化", 24, 500, latin=False)
        label("D_AGE_EN", "Battery Age", 24, 500, latin=False)
        label("D_CYCLES", "机械快门动作次数", 24, 500, latin=False)
        label("D_CYCLES_EN", "Shutter Cycles", 24, 500, latin=False)
    if not live:
        _switch("D_ENABLED", True, encode)
        _switch("D_DISABLED", False, encode)
    _tile("D_GRID", 46, encode)
    symbol("D_NEXT", "right", 30)
    # Each group is contiguous, so the renderer can index it by category.
    if live:
        from card.live.menu_icons import PREF_ICONS, film_cartridge, menu_icon

        for i, category in enumerate(LIVE_GRID):
            icon = {4: "color", 5: "power"}.get(category, PAGES[category - 1][0])
            encode(f"D_ICON_{i}", menu_icon(icon))
        encode("D_CARTRIDGE", film_cartridge())
        for i, icon in enumerate(PREF_ICONS):
            encode(f"D_PREF_ICON_{i}", menu_icon(icon))
    else:
        for i, (icon, _, _) in enumerate(PAGES):
            symbol(f"D_ICON_{i}", icon, 84)
        _tile("D_ICON_11", 84, encode, controls=True)
    if not live:
        for i, (icon, _, _) in enumerate(PAGES):
            symbol(f"D_SMALL_{i}", icon, 46)
    starts = [0]
    for _, _, rows in PAGES:
        starts.append(starts[-1] + len(rows))
    # The same title can share compressed data across grid, header and row.
    titles = [title for _, title, _ in PAGES]
    categories = [*titles, CONTROL]
    entries = [word for _, _, rows in PAGES for word in rows]
    if live:
        titles = categories = [
            LIVE_NAMES.get(c, PAGES[c - 1][1]) for c in LIVE_GRID
        ]
        menu_px = _menu_size(categories)
        overrides = {
            "Color": ("饱和度", "Saturation"),
            "Exposure Comp.": ("曝光补偿", "Exposure Compensation"),
            "MOD Badge": ("自定义取景组合", "Custom Overlays"),
            "Image Quality": ("图像格式", "Image Format"),
            "Custom Preset": ("自定义配置", "Custom Profiles"),
        }
        entries = [overrides.get(pair[1], pair) for pair in entries]
        preferences = (
            ("触摸", "Touch"),
            ("水平仪校准", "Spirit Level Calibration"),
            ("关于", "About"),
            ("自动对焦", "Autofocus"),
            ("测光模式", "Exposure Metering"),
            ("驱动模式", "Drive Mode"),
        )
        groups = (
            ("曝光控制", "Exposure Control"),
            ("拍摄", "Shooting"),
            ("自动对焦", "Autofocus"),
            ("降噪", "Noise Reduction"),
            ("图像调整", "Image Adjustments"),
            ("色调曲线", "Tone Curve"),
            ("取景", "Live View"),
            ("菜单", "Menu"),
            ("快门功能", "Shutter Function"),
            ("自动感光度范围", "Auto ISO Limits"),
            ("手动对焦", "Manual Focus"),
            ("亮度", "Brightness"),
        )
        notes = (
            ("M 档补偿需自动 ISO。", "Use Auto ISO for exposure compensation in M mode."),
            ("触摸移动对焦点或自动对焦。", "Choose how a tap controls focus."),
            ("可选大、中、小。", "Choose Large, Medium or Small."),
            ("高降噪会减少细节。", "Stronger noise reduction can soften fine details."),
            ("选择预设或调整色温。", "Choose a preset or adjust the colour temperature."),
            ("2 秒或 10 秒。", "Delay the shutter by 2 or 10 seconds."),
            ("按 DISP/BACK 切换。", "Press DISP/BACK to cycle through the selected views."),
            ("切换菜单时显示动画。", "Animate transitions between menu pages."),
        )
        # BODY_* and ISO_* in live/adjustments.h, independent of the Q slots.
        adjustments = (
            ("快门类型", "Shutter Type"), ("AF 辅助灯", "AF Assist Light"),
            ("合焦提示音", "AF Result Sound"), ("手动对焦助手", "MF Assist"),
            ("峰值颜色", "Peaking Color"), ("峰值强度", "Peaking Strength"),
            ("后屏亮度", "Rear Screen Brightness"), ("取景器亮度", "EVF Brightness"),
            ("自动关机", "Power Off"), ("取景器自动亮度", "EVF Auto-Brightness"),
            ("自动感光度组", "Auto ISO"),
            ("最大感光度", "Maximum"), ("默认感光度", "Default ISO"),
            ("最低快门速度", "Min. Shutter Speed"),
        )
        # Short enough for the right column even with the longest header.
        choices_body = (
            ("机械", "Mechanical"), ("电子", "Electronic"), ("机械 + 电子", "MS + ES"),
            ("高", "High"), ("中", "Medium"), ("低", "Low"), ("关闭", "Off"),
            ("关闭", "Off"), ("数码裂像", "Digital Split Image"),
            ("数码微棱镜", "Digital Microprism"), ("峰值对焦", "Focus Peaking"),
            ("白色", "White"), ("红色", "Red"), ("蓝色", "Blue"), ("黄色", "Yellow"),
            ("低", "Low"), ("高", "High"),
            ("5 分钟", "5 min"), ("2 分钟", "2 min"), ("1 分钟", "1 min"),
            ("30 秒", "30 s"), ("15 秒", "15 s"), ("关闭", "Off"),
            ("AUTO1", "AUTO1"), ("AUTO2", "AUTO2"), ("AUTO3", "AUTO3"),
            ("自动", "Auto"),
        )
        # Same order as the native Q selectors (including timer and DR).
        wheel = (
            ("大", "Large"), ("中", "Medium"), ("小", "Small"),
            ("2 秒", "2 s"), ("10 秒", "10 s"), ("关闭", "Off"),
            ("自动", "Auto"), ("100%", "100%"), ("200%", "200%"), ("400%", "400%"),
            ("超精细", "Super Fine"), ("精细", "Fine"), ("标准", "Normal"),
            ("超精细 + RAW", "Super Fine + RAW"), ("精细 + RAW", "Fine + RAW"),
            ("标准 + RAW", "Normal + RAW"), ("RAW", "RAW"),
            ("TTL 自动", "TTL Auto"), ("TTL 标准", "TTL Standard"),
            ("TTL 慢速同步", "TTL Slow"), ("手动", "Manual"),
            ("频闪", "Multi"), ("指令", "Commander"), ("关闭", "Off"),
        )
    for lang, suffix, px in ((0, "", 22), (1, "_EN", 24)):
        for group, words in (("CAT", categories), ("HEAD", titles), ("ROW", entries)):
            for i, pair in enumerate(words):
                name = f"D_{group}{suffix}_{i}"
                if live:
                    if lang and group != "ROW":
                        label(name, pair[lang], 39 if group == "HEAD" else menu_px, 350, latin=False)
                    else:
                        label(name, pair[lang], 48 if lang else 39, 600, latin=False)
                else:
                    label(name, pair[lang], px, 500, latin=bool(lang))
        if live:
            for i, pair in enumerate(choices_body):
                label(f"D_BODY{suffix}_{i}", pair[lang], 48 if lang or pair[1].startswith("AUTO") else 39, 600, latin=False)
            for i, pair in enumerate(choices_body):
                # A light, larger face in the centre of the moving wheel.
                # Reuse the normal weight for longer titles so both the
                # parent and the wheel can share their Chinese glyphs.
                large = pair[1].startswith("AUTO") or (lang and len(pair[1]) <= 10)
                size = 62 if large else 48 if lang else 39
                label(f"D_BODY_ACTIVE{suffix}_{i}", pair[lang], size, 350 if large else 600, latin=False)
            for i, pair in enumerate(adjustments):
                label(f"D_ADJUST{suffix}_{i}", pair[lang], 48 if lang else 39, 600, latin=False)
            for i, pair in enumerate(preferences):
                label(f"D_PREF{suffix}_{i}", pair[lang], 48 if lang else 39, 600, latin=False)
            for i, pair in enumerate(groups):
                label(f"D_GROUP{suffix}_{i}", pair[lang], 33 if lang else 27,
                      350 if lang else 500, latin=False)
            for i, pair in enumerate(notes):
                label(f"D_NOTE{suffix}_{i}", pair[lang], 27, 500, latin=bool(lang))
            for i, pair in enumerate(wheel):
                size = 48 if lang or 7 <= i < 10 else 39
                label(f"D_WHEEL{suffix}_{i}", pair[lang], size, 600, latin=False)
            # The central strip is a magnifier. Render each scale from
            # the font to keep the stroke edges clean while dragging.
            for scale, px_en, px_zh in (("NEAR", 62, 51), ("ACTIVE", 80, 66)):
                for i, pair in enumerate(wheel):
                    size = px_en if lang or 7 <= i < 10 else px_zh
                    weight = 350
                    if i >= 10:
                        # Longer format and flash choices share the parent
                        # alphabet for neighbours and the medium wheel face
                        # for the magnified centre.
                        if scale == "NEAR":
                            size, weight = (48 if lang else 39), 600
                        else:
                            size = 62 if lang else 51
                    label(f"D_{scale}{suffix}_{i}", pair[lang], size, weight, latin=False)
    if live:
        # The same alphabet as the magnified wheel. Keep multi-second
        # exposures distinct from the reciprocal speeds.
        for i, ch in enumerate("0123456789/″"):
            label(f"D_BODY_NUMBER_{i}", ch, 62, 350, latin=False)
    choices = (
        "单点", "区域", "广域 / 跟踪", "全部",
        "仅人脸", "自动选眼", "右眼优先", "左眼优先", "关闭",
        "动物", "鸟类", "汽车", "摩托车 / 自行车", "飞机", "火车", "关闭",
    )
    for i, word in enumerate(choices):
        label(f"D_AF_NAME_{i}", word, 20, 500, latin=False)
    english = (
        "Spot", "Zone", "Wide / Tracking", "All",
        "Face", "Auto Eye", "Right Eye", "Left Eye", "Off",
        "Animal", "Bird", "Car", "Bike", "Airplane", "Train", "Off",
    )
    for i, word in enumerate(english):
        label(f"D_AF_NAME_EN_{i}", word, 20, 500)
    if live:
        # Parent values use the settings list type size, not the small tile captions.
        for suffix, words, size in (("", choices, 39), ("_EN", english, 48)):
            for i, word in enumerate(words):
                label(f"D_AF_VALUE{suffix}_{i}", word, size, 600, latin=False)
    label("D_OBJECTS_EN", "Animals & Vehicles", 22, 500)
    label("D_OBJECTS", "动物与交通工具", 22, 500, latin=False)
    from card.focus_assets import bake_focus_icons

    bake_focus_icons(encode)
    return starts
