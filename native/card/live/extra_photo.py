"""Additional still-photo settings for the GFX100RF 1.14 menu task.

Offsets below refer to the stock ffboot.bin menu descriptors. Each has a
UI_SETP key at +8, an option list at *(+32) (16-byte rows, 0x7ffffffe end)
and matching display records at *(+40) (96-byte rows). Keep the first word
of each option row in display order. The native setter handles conversion
through the tables at 0x1c6f228. Check stock_param_allowed for each choice
at use time, particularly for the physical dials and external flash.
"""


def _same(pairs):
    return [(index, value, value) for index, value in pairs]


def _scale(top):
    return _same((top - n, f"{n:+d}" if n else "0") for n in range(top, -top - 1, -1))


def _thirds(n):
    whole, fraction = divmod(abs(n), 3)
    if not fraction:
        return str(whole)
    return (f"{whole} " if whole else "") + f"{fraction}/3"


_ON_0 = [(0, "On", "开"), (1, "Off", "关")]
_ON_1 = [(1, "On", "开"), (0, "Off", "关")]
_EFFECT = [(2, "Strong", "强"), (1, "Weak", "弱"), (0, "Off", "关")]

# 0x19988a8 uses the 100RF entries in 0x18543f8. Aspect modes in the
# third column are 0, 1, 2, 4, 13, 12, 3, 6, 5. GET uses 0x140e4e8.
_ASPECT = _same([
    (35, "4:3"), (36, "3:2"), (37, "16:9"), (39, "65:24"), (43, "17:6"),
    (42, "3:4"), (38, "1:1"), (41, "7:6"), (40, "5:4"),
])

_QUALITY = [
    (1875, "Aspect Ratio", "画幅比例", _ASPECT),
    (2425, "RAW Compression", "RAW 压缩", [  # 0x194e468
        (0, "Uncompressed", "无压缩"), (1, "Lossless", "无损压缩"),
        (2, "Compressed", "压缩"),
    ]),
    (2427, "JPEG/HEIF", "JPEG/HEIF", _same(enumerate(["JPEG", "HEIF"]))),  # 0x1943990
    (268, "Color Space", "色彩空间", _same(enumerate(["sRGB", "Adobe RGB"]))),  # 0x1912bc0
    (1979, "D Range Priority", "D 范围优先", [  # 0x1959a68
        (0, "Auto", "自动"), (2, "Strong", "强"), (3, "Weak", "弱"), (4, "Off", "关"),
    ]),
    (225, "Long Exposure NR", "长曝光降噪", _ON_0),  # 0x19861c8
    (243, "Auto Update Presets", "自动更新自定义设置", _ON_0),  # 0x189a910
]

_FILM = [
    # 0x190fac0 and 0x190e9e8. SET 0x2e70264/0x2e70288 applies each
    # axis independently. 0x1854be8 and 0x1854988 map 0..36 to +18..-18.
    (1962, "Mono Warm/Cool", "黑白色调冷暖", _scale(18)),
    (1965, "Mono Red/Green", "黑白色调红绿", _scale(18)),
    # Grain 269 is a submenu. Its strength and size have separate keys.
    (270, "Grain Strength", "颗粒强度", [  # 0x191c780
        (0, "Strong", "强"), (1, "Weak", "弱"), (2, "Off", "关"),
    ]),
    (271, "Grain Size", "颗粒大小", [(0, "Large", "大"), (1, "Small", "小")]),  # 0x191c908
    (273, "Color Chrome", "彩色正片效果", _EFFECT),  # 0x1912a00
    (274, "Color Chrome Blue", "彩色正片蓝色", _EFFECT),  # 0x1912220
    (275, "Smooth Skin", "柔肤效果", _EFFECT),  # 0x1950f80
    (1681, "Clarity", "清晰度", _scale(5)),  # 0x19127d0
    # GET 0x2e800e4/0x2e8018c and SET 0x2e70648/0x2e706a4 route to
    # the active WB type at 0x284943c, including the custom WB slots.
    (1998, "WB Red Shift", "白平衡红色偏移", _scale(9)),  # 0x19031f0
    (2043, "WB Blue Shift", "白平衡蓝色偏移", _scale(9)),  # 0x1901cf0
]

_SHOOTING = [
    (1684, "ND Filter", "ND 滤镜", _ON_0),  # 0x19470b0
    (29, "Digital Teleconverter", "数码增距", [  # 0x1951bc0
        (3, "80 mm", "80 mm"), (2, "63 mm", "63 mm"), (1, "45 mm", "45 mm"),
        (0, "Off", "关"),
    ]),
    (2419, "Flicker Reduction", "防闪烁", [  # 0x1906440
        (0, "All Frames", "所有画面"), (2, "First Frame", "仅首张"), (3, "Off", "关"),
    ]),
    (2421, "Flickerless SS", "无闪烁快门微调", _ON_0),  # 0x191d1c8
    (2176, "Save Self-Timer", "保留自拍设置", _ON_1),  # 0x194ee40
    (2177, "Self-Timer Lamp", "自拍指示灯", _ON_1),  # 0x194f1c0
    (1687, "Exposure Smoothing", "间隔拍摄曝光平滑", _ON_1),  # 0x1923cc0
    (1688, "Interval Priority", "间隔优先", _ON_1),  # 0x1921e58
    # 0x18a45e8, DRV_MULTIEXPOSURE_*. Save the blend preference only via
    # stock_set_setting(2417, index, 0). Its 0x1866838 mapping is identity.
    # The original initialization at 0x1412604 reads this value. Using the
    # DRIVE setter at 0x2e7a0ec would also enter multiple exposure mode.
    (2417, "Multi-Exposure Blend", "多重曝光合成方式", [
        (0, "Additive", "加法"), (1, "Average", "平均"),
        (2, "Bright", "明亮"), (3, "Dark", "黑暗"),
    ]),
]

# 0x1919418, 0x1919d80 and 0x191a6e8 have the same sparse indices as
# the photo Q film selector in selectors.h. The three slots are independent.
_BKT_FILMS = _same([
    (0, "PROVIA"), (3, "Velvia"), (1, "ASTIA"), (14, "CLASSIC CHROME"),
    (17, "REALA ACE"), (13, "PRO Neg. Hi"), (12, "PRO Neg. Std"),
    (15, "Classic Neg."), (16, "Nostalgic Neg."), (18, "ETERNA"),
    (19, "ETERNA Bleach Bypass"), (21, "ACROS"), (23, "ACROS + Y"),
    (22, "ACROS + R"), (24, "ACROS + G"), (8, "Monochrome"),
    (10, "Monochrome + Y"), (9, "Monochrome + R"), (11, "Monochrome + G"), (5, "Sepia"),
])

# 0x1916dd0, 0x19172d8 and 0x19177e0. The stock digit keys use the raw
# index directly. GET 0x2e7faec splits the frame count in 2166. SET 0x2e7290c
# recombines all three digits, enforces a minimum of 1 and calls 0x1403a08
# to update the active count. 0x2e95af4 rejects zero units below 10 frames.
_DIGITS = _same((i, str(i)) for i in range(9, -1, -1))

_BRACKETING = [
    (2157, "AE BKT Frames", "包围曝光张数", _same([  # 0x1903f80
        (3, "+3"), (2, "+2"), (7, "±9"), (6, "±7"),
        (5, "±5"), (4, "±3"), (0, "-2"), (1, "-3"),
    ])),
    # 0x1904808 uses step glyphs 0xff000dad to 0xff000db5, in thirds of an EV.
    (2158, "AE BKT Step", "包围曝光步长", _same((i, _thirds(i + 1)) for i in range(9))),
    (2160, "AE BKT Drive", "包围曝光拍摄方式", [  # 0x1903998
        (0, "Single", "单张"), (1, "Continuous", "连拍"),
    ]),
    # 0x19041e8 uses ICO_VALS_AEORDER_0PM, 0MP, M0P and P0M.
    (2161, "AE BKT Order", "包围曝光顺序", _same(enumerate(["0 + -", "0 - +", "- 0 +", "+ 0 -"]))),
    (1953, "Film BKT 1", "胶片包围 1", _BKT_FILMS),
    (1954, "Film BKT 2", "胶片包围 2", _BKT_FILMS),
    (1955, "Film BKT 3", "胶片包围 3", _BKT_FILMS),
    (2163, "Focus BKT Mode", "对焦包围模式", [  # 0x19186f8
        (0, "Manual", "手动"), (1, "Auto", "自动"),
    ]),
    (2167, "Focus BKT Hundreds", "对焦包围张数百位", _DIGITS),
    (2168, "Focus BKT Tens", "对焦包围张数十位", _DIGITS),
    (2169, "Focus BKT Units", "对焦包围张数个位", _DIGITS),
    (2170, "Focus BKT Step", "对焦包围步长", _same((i, str(i + 1)) for i in range(9, -1, -1))),  # 0x1918688
    (2171, "Focus BKT Interval", "对焦包围间隔", [  # 0x1917d58
        (i, f"{i} s", f"{i} 秒") for i in range(10, -1, -1)
    ]),
]

# Q descriptor 0x18f50a0 has 31 signed text labels at 0x18f44a0 + 96*i + 16.
_FLASH_EV = _same(
    (n + 15, ("+" if n > 0 else "-" if n < 0 else "") + _thirds(n))
    for n in range(-15, 16)
)
# 0x18add10. UI_FLASH_POW_RATIO names at 0x1768c28..0x1768f30 give the
# camera's rounded denominators for 0x18592e8, then OFF. SET 0x2e71cac
# routes through 0x141f6ec for the active accessory and flash mode.
_POWER = _same(
    (i, f"1/{denominator}") for i, denominator in enumerate((
        1, 1.3, 1.6, 2, 2.5, 3.2, 4, 5, 6.3, 8, 10, 13, 16, 20, 25, 32,
        40, 51, 64, 81, 102, 128, 161, 203, 256, 323, 406, 512,
    ))
) + [(28, "Off", "关")]
_FLASH = [
    (3120, "Flash Compensation", "闪光补偿", _FLASH_EV),
    (3121, "Flash Power", "闪光输出", _POWER),
    # 0x18ae640. SET 0x2e71d28 selects the accessory's own sync subkey.
    (3100, "Flash Sync", "闪光同步", [
        (0, "Front Curtain", "前帘同步"), (1, "Rear Curtain", "后帘同步"),
        (2, "Auto FP", "自动 FP"),
    ]),
    (3111, "Flash Coverage", "闪光覆盖角", [  # 0x18aa388
        (1, "Narrow", "窄"), (0, "Normal", "标准"), (2, "Wide", "宽"),
    ]),
    (3105, "Red Eye Removal", "消除红眼", [(3, "Flash", "闪光"), (0, "Off", "关")]),  # 0x18afb78
    (2182, "TTL Lock Mode", "TTL 锁定模式", [  # 0x18afd38
        (0, "Last Flash", "上次闪光"), (1, "Metering Flash", "测光闪光"),
    ]),
    (3140, "LED Light", "LED 灯", [  # 0x18af478
        (0, "Catchlight", "眼神光"), (1, "AF Assist", "对焦辅助"),
        (2, "AF + Catchlight", "对焦辅助和眼神光"), (3, "Off", "关"),
    ]),
    (3084, "Commander Group", "主控组", [  # 0x18af9b8
        (0, "A", "A"), (1, "B", "B"), (2, "C", "C"), (3, "Off", "关"),
    ]),
    (3138, "Wireless Channel", "无线频道", _same(enumerate("1234"))),  # 0x18af718
]

GROUPS = [
    ("Image Quality", "图像质量", _QUALITY),
    ("Film Effects", "胶片效果", _FILM),
    ("Shooting", "拍摄设置", _SHOOTING),
    ("Bracketing", "包围拍摄", _BRACKETING),
    ("Flash", "闪光设置", _FLASH),
]
