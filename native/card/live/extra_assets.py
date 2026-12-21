"""Bilingual signs used by the rear LCD preview's native modal pages."""


def extra(label):
    titles = [
        ("Spirit Level", "水平仪", 30),
        ("Default", "默认", 26),
        ("Custom", "自定义", 26),
        ("Calibrate", "校准", 27),
        ("No tilt input", "无姿态数据", 24),
        ("White Balance", "白平衡", 31),
        ("Temperature", "色温", 24),
        ("Tint", "色调", 24),
        ("Manual", "手动", 24),
        ("Camera", "机身", 24),
        ("Presets", "预设", 22),
        ("K", "K", 26),
        ("AUTO", "自动", 26),
        ("Not applied", "未应用", 21),
    ]
    items = [
        ("Auto · White", "自动 · 白色优先"),
        ("Auto", "自动"),
        ("Auto · Ambience", "自动 · 氛围优先"),
        ("Custom 1", "自定义 1"),
        ("Custom 2", "自定义 2"),
        ("Custom 3", "自定义 3"),
        ("Manual", "手动色温"),
        ("Daylight", "日光"),
        ("Cloudy", "阴天"),
        ("Fluorescent 1", "荧光灯 1"),
        ("Fluorescent 2", "荧光灯 2"),
        ("Fluorescent 3", "荧光灯 3"),
        ("Incandescent", "白炽灯"),
        ("Underwater", "水下"),
    ]
    for i, code in enumerate(
        ("AW", "A", "AA", "C1", "C2", "C3", "K", "D", "C", "F1", "F2", "F3", "T", "U")
    ):
        label(f"D_WBC_{i}", code, 31, 600, latin=True)
    label("D_WBC_TAG", "WB", 17, 600, latin=True)
    shooting = [
        ("Exposure Metering", "测光模式"),
        ("Multi", "多重"),
        ("Centre Weighted", "中央重点"),
        ("Spot", "点测光"),
        ("Average", "平均"),
        ("Drive Mode", "驱动模式"),
        ("Single", "单张"),
        ("Continuous H", "高速连拍"),
        ("Continuous L", "低速连拍"),
        ("ISO BKT", "感光度包围"),
        ("WB BKT", "白平衡包围"),
        ("Bracketing", "包围拍摄"),
        ("Self Timer", "自拍"),
        ("Touch Focus", "触摸对焦"),
        ("Off", "关闭"),
        ("Move AF Point", "移动对焦点"),
        ("Touch AF", "触摸自动对焦"),
        ("Custom Overlays", "自定义取景组合"),
        ("Exposure Info", "曝光信息"),
        ("Histogram + Exp. Info", "直方图 + 曝光信息"),
        ("Grid + Exp. Info", "网格线 + 曝光信息"),
        ("Distance Scale + Exp. Info", "距离标尺 + 曝光信息"),
        ("Spirit Level + Exp. Info", "水平仪 + 曝光信息"),
        ("Combined", "组合"),
        ("2 s", "2 秒"),
        ("10 s", "10 秒"),
        ("Interval Shooting", "间隔拍摄"),
        ("Hours", "小时"),
        ("Frames", "张数"),
        ("Start Delay  ·  h m", "启动延迟  ·  时 分"),
        ("Start", "开始"),
        ("Stop", "停止"),
        ("Histogram", "直方图"),
        ("Grid", "网格线"),
        ("Distance Scale", "距离标尺"),
        ("Spirit Level", "水平仪"),
        ("Minutes", "分钟"),
        ("Seconds", "秒"),
    ]
    for i, code in enumerate(
        (
            "ISO",
            "6 fps",
            "4 fps",
            "3 fps",
            "±1/3",
            "±2/3",
            "±1",
            "±2",
            "±3",
            "AE",
            "Film",
            "DR",
            "AF",
        )
    ):
        label(f"D_OPT_{i}", code, 20 if i else 16, 600, latin=True)
    # Meter, drive, touch, level and active profile in parent-list type.
    # Share glyphs with the catalogue, keeping small captions in the pickers.
    current = shooting[1:5] + shooting[6:12] + shooting[14:17] + titles[1:3]
    current += [(f"C{i}", f"C{i}") for i in range(1, 8)] + [("None", "无")]
    for language in range(2):
        for i, item in enumerate(current):
            size = 39 if language and item[0] != item[1] else 48
            label(f"D_CURRENT_{language}_{i}", item[language], size, 600, latin=False)
        for i, item in enumerate(shooting):
            name = f"D_SH_{language}_{i}"
            if 17 <= i <= 23 or 32 <= i <= 35:
                heading = not language and i in (17, 23)
                size = 33 if heading else 39 if language else 48
                label(name, item[language], size, 350 if heading else 600, latin=False)
            elif 26 <= i <= 31 or i >= 36:
                size = 39 if language or i in (26, 30, 31) else 33
                label(name, item[language], size, 600 if language else 350, latin=False)
            else:
                label(name, item[language], 23, 500, latin=not language)
        for i, item in enumerate(titles):
            label(
                f"D_SP_{language}_{i}", item[language], item[2], 500, latin=not language
            )
        for i, item in enumerate(items):
            label(f"D_WB_{language}_{i}", item[language], 27, 500, latin=not language)

    # Keep manufacturer names unchanged across locales. Label order follows
    # the physical photo Q lists, including the monochrome filter variants.
    films = (
        ("PROVIA", "PR"),
        ("Velvia", "V"),
        ("ASTIA", "A"),
        ("CLASSIC CHROME", "CC"),
        ("REALA ACE", "RA"),
        ("PRO Neg. Hi", "NH"),
        ("PRO Neg. Std", "NS"),
        ("Classic Neg.", "CN"),
        ("Nostalgic Neg.", "NN"),
        ("ETERNA", "ET"),
        ("ETERNA Bleach Bypass", "EB"),
        ("ACROS", "AC"),
        ("ACROS + Y", "AY"),
        ("ACROS + R", "AR"),
        ("ACROS + G", "AG"),
        ("Monochrome", "M"),
        ("Monochrome + Y", "MY"),
        ("Monochrome + R", "MR"),
        ("Monochrome + G", "MG"),
        ("Sepia", "S"),
    )
    for i, (name, _) in enumerate(films):
        label(f"D_VALUE_{i}", name, 27, 500)
    for i, word in enumerate(("100%", "200%", "400%"), len(films)):
        label(f"D_VALUE_{i}", word, 27, 500)
    for i, (_, code) in enumerate(films):
        label(f"D_STOCK_{i}", code, 21, 700, -0.5)
    for i, word in enumerate(("L", "M", "S", "C1", "C2", "C3", "C4", "C5", "C6", "C7")):
        label(f"D_TAG_{i}", word, 36, 600)
    for language in range(2):
        for i, item in enumerate(
            (
                ("None", "无"),
                ("Unavailable", "不可用"),
                ("Custom Profiles", "自定义设置"),
                ("Cancel", "取消"),
                ("Save", "保存"),
                ("Empty", "空白"),
                ("Saved", "已保存"),
                ("Save current settings", "保存当前设置"),
                ("Update", "更新"),
            )
        ):
            label(
                f"D_SELECT_{language}_{i}", item[language], 27, 500, latin=not language
            )
