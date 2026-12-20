"""GFX100RF 1.14 native AF, LCD and selective-lock checkbox lists."""

# All child descriptors below have two native indices, checked first. The
# common SET path at 0x2e7ac70 stores the selected child independently.
_INCLUDE = [(0, "Include", "选中"), (1, "Exclude", "不选")]
_SHOW = [(0, "Show", "显示"), (1, "Hide", "隐藏")]


def _rows(items, choices):
    return [(key, en, zh, choices) for key, en, zh in items]


def _af_all(first, last):
    # 2529 -> 288 and 289 at 0x190b840 and 0x1908af8. The two lists
    # store independent selections, with at least one mode in each list.
    modes = [
        *((f"Single Point {n}", f"单点 {n}") for n in range(1, 7)),
        *((f"Zone {n}x{n}", f"区域 {n}x{n}") for n in (3, 5, 7)),
        *((f"Custom Zone {n}", f"自定义区域 {n}") for n in range(1, 4)),
        last,
    ]
    return _rows(((key, en, zh) for key, (en, zh) in enumerate(modes, first)), _INCLUDE)


GROUPS = [
    ("AF-S All", "AF-S 全部", _af_all(2477, ("Wide", "广域"))),
    ("AF-C All", "AF-C 全部", _af_all(2490, ("Tracking", "跟踪"))),
    # LCD custom display 2335 at 0x1914600. Its option index is key - 2336.
    # Keep the firmware's order and skip movie, mic and branding entries.
    (
        "LCD Guides",
        "LCD 辅助显示",
        _rows(
            [
                (2340, "Framing Guide", "构图网格"),
                (2356, "Focus Frame", "对焦框"),
                (2373, "Focus Indicator", "对焦指示"),
                (2345, "AF Distance", "AF 距离标尺"),
                (2346, "MF Distance", "MF 距离标尺"),
                (2343, "Histogram", "直方图"),
                (2369, "Highlight Alert", "高光警告"),
                (2358, "Shooting Mode", "拍摄模式"),
                (2341, "Shutter/Aperture/ISO", "快门/光圈/ISO"),
                (2359, "Info Background", "信息背景"),
                (2354, "Exp. Comp. Value", "曝光补偿数值"),
                (2353, "Exp. Comp. Scale", "曝光补偿标尺"),
            ],
            _SHOW,
        ),
    ),
    (
        "LCD Shooting",
        "LCD 拍摄信息",
        _rows(
            [
                (2357, "Focus Mode", "对焦模式"),
                (2349, "Metering", "测光模式"),
                (2361, "Shutter Type", "快门类型"),
                (2350, "Flash", "闪光灯"),
                (2360, "Drive Mode", "驱动模式"),
                (2367, "Touch Mode", "触摸模式"),
                (2344, "White Balance", "白平衡"),
                (2351, "Film Simulation", "胶片模拟"),
                (2352, "Dynamic Range", "动态范围"),
                (2366, "Boost", "增强模式"),
            ],
            _SHOW,
        ),
    ),
    (
        "LCD Status",
        "LCD 状态信息",
        _rows(
            [
                (2336, "Frames Remaining", "剩余张数"),
                (2337, "Image Size/Quality", "图像尺寸/质量"),
                (2383, "Aspect Ratio", "画幅比例"),
                (2338, "Digital Teleconverter", "数码增距"),
                (2368, "Network Status", "网络状态"),
                (2347, "Guidance", "操作提示"),
                (2374, "No Card Warning", "无卡提示"),
                (2375, "Date and Time", "日期时间"),
                (2348, "Battery", "电量"),
                (2365, "Frame Outline", "画面边框"),
            ],
            _SHOW,
        ),
    ),
    # 1293 at 0x1971580 only selects lock targets. The checks at 0x142307c
    # use index 0 as included. Only edit with 1292 and 3074 both unlocked.
    # Never expose lock activation, Q (1308) or DISP/BACK (1310) here.
    (
        "Photo Lock List",
        "拍摄锁定项目",
        _rows(
            [
                (1294, "Focus Mode", "对焦模式"),
                (1295, "Aperture", "光圈"),
                (1296, "Shutter Speed", "快门速度"),
                (1297, "ISO", "ISO"),
                (1298, "Exposure Comp.", "曝光补偿"),
                (1357, "White Balance", "白平衡"),
                (1359, "Film Simulation", "胶片模拟"),
                (1354, "Face/Eye AF", "人脸/眼部 AF"),
                (1355, "Subject Detection", "主体识别"),
                (1305, "Metering", "测光模式"),
                (1356, "Touch Mode", "触摸模式"),
                (1299, "Drive Mode", "驱动模式"),
                (1307, "Program Shift", "程序偏移"),
                (1369, "Color Space", "色彩空间"),
                (1352, "AF Mode", "AF 模式"),
            ],
            _INCLUDE,
        ),
    ),
    (
        "Control Lock List",
        "按键锁定项目",
        _rows(
            [
                (1317, "AE-L/AF-L", "AE-L/AF-L"),
                (1371, "Focus Lever", "对焦杆"),
                (1325, "Fn1", "Fn1"),
                (1327, "Fn2", "Fn2"),
                *((1337 + n, f"Touch Fn{n}", f"触摸 Fn{n}") for n in range(1, 5)),
                (1375, "Front Dial", "前拨盘"),
                (1376, "Rear Dial", "后拨盘"),
                (1390, "Teleconverter Lever", "数码增距杆"),
                (1396, "Aspect Dial", "画幅比例拨盘"),
                (1388, "Control Ring", "控制环"),
            ],
            _INCLUDE,
        ),
    ),
]
