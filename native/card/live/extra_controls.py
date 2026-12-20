"""GFX100RF photo controls, English and Simplified Chinese, firmware 1.14.

Each address below identifies the 16-byte option records in stock ffboot.bin.
The descriptor pairs the key (+8) with this list (+32) and the 96-byte label
records (+40). The first word of each option is the SETPARAM index. The two
label references at +8/+16 resolve to MSG names at 0x1264ca0 + 12 * message
ID or to literal strings. Stop at index 0x7ffffffe. The menu may intentionally
skip or reverse indices.

Checked against the option translations at 0x1c6f228 + 8 * key, the read/write
dispatchers at 0x2e7cc24/0x2e6ef40 and the settings table at 0x184d8d4.
The generic SET case at 0x2e7ac70 converts to the saved value itself. Always
query 0x2e83fa4 for the actual option and read back the index after a change.
"""

_ON_OFF = [(0, "On", "开"), (1, "Off", "关")]
_REVERSED = [(1, "On", "开"), (0, "Off", "关")]
_PRIORITY = [(0, "Release", "释放"), (1, "Focus", "对焦")]
_HOLD = [(0, "Hold", "按住"), (1, "Toggle", "切换")]
_VOLUME = [(0, "High", "高"), (1, "Medium", "中"), (2, "Low", "低"), (3, "Off", "关")]
_SOUND = [(i, f"Sound {i + 1}", f"音色 {i + 1}") for i in range(3)]
_LCD_VALUES = ("+5", "+4", "+3", "+2", "+1", "0", "-1", "-2", "-3", "-4", "-5")
_LCD = [(10 - i, s, s) for i, s in enumerate(_LCD_VALUES)]
_DIAL = [
    (0, "Shutter Speed", "快门速度"),
    (1, "Aperture", "光圈"),
    (2, "Exposure Comp.", "曝光补偿"),
    (3, "ISO", "感光度"),
    (5, "Aspect Ratio", "长宽比"),
    (6, "None", "无"),
]
# Both arrow pairs are icons. The factory front and rear bytes at
# 0x27dfbd0 + 0x9f1/0x9f2 are zero. 0x2ea9b88 tests them independently.
_DIRECTION = [(0, "Standard", "标准"), (1, "Reverse", "反向")]

# Zone 1/2/3, X then Y: 0x190bf40/0x190c2f8, 0x190c5d0/0x190c988,
# 0x190cc60/0x190d018. Only even indices appear in the menus. Column
# 3 in the translation at 0x1871958 gives index + 1 points. SET 0x2e770b8.
_ZONES = [
    (
        2503 + 2 * i + axis,
        f"Zone {i + 1} {en}",
        f"区域 {i + 1} {zh}",
        [(n, str(n + 1), str(n + 1)) for n in range(0, count, 2)],
    )
    for i in range(3)
    for axis, (en, zh, count) in enumerate([("Width", "宽度", 13), ("Height", "高度", 9)])
]

GROUPS = [
    ("Autofocus", "自动对焦", [
        # 0x1905b10, 0x18f09f8. SET 0x2e77514 applies the chosen profile.
        (2107, "AF-C Preset", "AF-C 预设", [
            (0, "1 Multi Purpose", "1 多用途"),
            (1, "2 Ignore Obstacles", "2 忽略障碍"),
            (2, "3 Changing Speed", "3 变速运动"),
            (3, "4 Sudden Subjects", "4 突然出现"),
            (4, "5 Erratic Motion", "5 不规则运动"),
            (5, "6 Custom", "6 自定义"),
        ]),
        # 0x2e77548/64/80 follow active key 2107. Only edit in Custom (5).
        # 0x186f6c8/0x186f768/0x186f728 list levels in descending order.
        # Presets 1..5 store Auto, Center, Auto, Front, Auto as 1,0,1,2,1
        # at 0x27dfbd0 + 0x945..949. The UI takes indices, not those bytes.
        (2115, "AF-C Tracking", "追踪灵敏度", [(i, str(4 - i), str(4 - i)) for i in range(5)]),
        (2124, "AF-C Speed", "速度追踪灵敏度", [(i, str(2 - i), str(2 - i)) for i in range(3)]),
        (2133, "AF-C Zone Switch", "区域切换", [
            (0, "Front", "前"), (1, "Auto", "自动"), (2, "Center", "中心"),
        ]),
        (2097, "AF by Orientation", "按方向存储对焦", [  # 0x19587d0
            (0, "Off", "关"), (1, "Area Only", "仅区域"), (2, "Mode and Area", "模式和区域"),
        ]),
        (2136, "AF Point Display", "焦点显示", _ON_OFF),  # 0x1906d70
        (2137, "Focus Point Wrap", "焦点循环", _ON_OFF),  # 0x1918880
        (2138, "Focus Points", "焦点数", [(0, "117", "117"), (1, "425", "425")]),  # 0x1918730
        (502, "Pre-AF", "预对焦", _ON_OFF),  # 0x1909ab8
        (1735, "Link Spot AE to AF", "点测光联动对焦", _ON_OFF),  # 0x1904a38
        (2324, "AF-S Priority", "AF-S 优先", _PRIORITY),  # 0x1906b78
        (2325, "AF-C Priority", "AF-C 优先", _PRIORITY),  # 0x1906600
    ]),
    ("Custom Zones", "自定义区域", _ZONES),
    ("Manual Focus", "手动对焦", [
        (2327, "AF + MF", "自动加手动对焦", _REVERSED),  # 0x191c0f0
        # 0x1945de0. Only in split-image mode (2258 index 1).
        (2268, "Split Image", "裂像类型", [(0, "Mono", "黑白"), (1, "Color", "彩色")]),
        (2523, "Link Assist to Ring", "辅助与对焦环联动", _ON_OFF),  # 0x1944c28
        (220, "Focus Check", "对焦确认", _ON_OFF),  # 0x196c730
        (2326, "Instant AF", "即时对焦", [(0, "AF-S", "AF-S"), (1, "AF-C", "AF-C")]),  # 0x19098c0
        (2429, "Depth of Field", "景深标尺", [  # 0x19147f8
            (0, "Pixel Basis", "像素"), (1, "Film Format", "底片格式"),
        ]),
    ]),
    ("LCD", "液晶屏", [
        # 0x197d9f0, 0x197e630 and 0x197df68 use literal +5 to -5.
        (325, "LCD Color", "屏幕色彩", _LCD),
        (335, "LCD Red", "屏幕红色偏移", _LCD),
        (334, "LCD Blue", "屏幕蓝色偏移", _LCD),
        (1288, "Auto Rotate Info", "自动旋转信息", _ON_OFF),  # 0x19619f0
        (308, "M Mode Preview", "手动曝光预览", [  # 0x198ea10
            (0, "Exposure + WB", "曝光和白平衡"), (2, "WB Only", "仅白平衡"), (3, "Off", "关"),
        ]),
        (311, "Natural Live View", "自然实时视图", _REVERSED),  # 0x196d098
        (3284, "Surround View", "环绕视图", [  # 0x197f0e8
            (0, "Black", "黑色"), (1, "Translucent", "半透明"), (2, "Frame", "边框"),
        ]),
        (1284, "Distance Unit", "距离单位", [(0, "m", "米"), (1, "ft", "英尺")]),  # 0x198a988
        (1286, "Dual Display", "双屏主画面", [  # 0x1990ae0
            (0, "Framing", "构图"), (1, "Focus", "对焦"),
        ]),
    ]),
    ("Fuji Display", "原厂显示", [
        # These adjust the body display preferences. Live has its own
        # opaque Q menu, spirit level, composition grid and overlay selection.
        (1196, "Spirit Level", "电子水平仪", [  # 0x197ebe0
            (1, "2D", "二维"), (2, "3D", "三维"), (0, "Off", "关"),
        ]),
        (1198, "Framing Guide", "构图网格", [  # 0x1985b00
            (0, "Grid 9", "九宫格"), (3, "Grid 24", "24 格"), (1, "HD", "高清构图"),
        ]),
        (1534, "Large Indicators", "大号指示器", _ON_OFF),  # 0x19725b0, LCD only
        (1551, "Info Contrast", "信息对比度", [  # 0x1972738
            (0, "High", "高"), (1, "Standard", "标准"), (2, "Low", "低"), (3, "Dark", "暗环境"),
        ]),
        (382, "Location Display", "显示位置信息", [(0, "On", "开"), (3, "Off", "关")]),  # 0x19729a0
        (1532, "Q Background", "快捷菜单背景", [  # 0x19483f0
            (0, "Transparent", "透明"), (1, "Black", "黑色"),
        ]),
    ]),
    ("Sound", "声音", [
        # VALM_SOUND_LV3, LV2, LV1, OFF in the same order as key 293.
        (294, "Self-Timer", "自拍提示音", _VOLUME),  # 0x198fb58
        (292, "Operation", "操作提示音", _VOLUME),  # 0x1961f30
        (300, "MS Volume", "机械快门音量", _VOLUME),  # 0x197f4d8
        (301, "ES Volume", "电子快门音量", _VOLUME),  # 0x1969ef0
        (303, "MS Sound", "机械快门音色", _SOUND),  # 0x197f2e0
        (304, "ES Sound", "电子快门音色", _SOUND),  # 0x1969cf8
    ]),
    ("Power", "电源", [
        (1600, "Performance", "性能", [(2, "Boost", "增强"), (0, "Normal", "普通")]),  # 0x1985d30
        (341, "Shooting Standby", "拍摄待机", [  # 0x198f7d8
            (0, "5 min", "5 分钟"), (1, "2 min", "2 分钟"), (2, "1 min", "1 分钟"),
            (3, "30 s", "30 秒"), (4, "15 s", "15 秒"), (5, "Off", "关"),
        ]),
        (342, "Auto Power Save", "自动省电", _ON_OFF),  # 0x1985eb8
    ]),
    ("Buttons", "按钮", [
        (2582, "Focus Lever", "对焦杆", [  # 0x196c538
            (0, "Lock", "锁定"), (1, "Press to Unlock", "按下解锁"), (2, "On", "开"),
        ]),
        (495, "Shutter AF (AF-S)", "半按对焦 AF-S", _ON_OFF),  # 0x1971c10
        (496, "Shutter AF (AF-C)", "半按对焦 AF-C", _ON_OFF),  # 0x1971a88
        (498, "Shutter AE (AF-S/M)", "半按曝光锁 AF-S/M", _ON_OFF),  # 0x1971778
        (499, "Shutter AE (AF-C)", "半按曝光锁 AF-C", _ON_OFF),  # 0x19715f0
        (216, "AE/AF Lock", "曝光对焦锁", _HOLD),  # 0x19048b0
        (217, "AWB Lock", "自动白平衡锁", _HOLD),  # 0x190d7c0
    ]),
    ("Dials", "拨盘与控制环", [
        # Front slot 1 only offers SS and F. Slot 2–4 and rear omit index
        # 4. SET 0x2e77abc/0x2e77aa8 accepts the index and saves the bit mask.
        (1406, "Front Dial 1", "前拨盘 1", _DIAL[:2]),  # 0x19633c0
        (1411, "Front Dial 2", "前拨盘 2", _DIAL),  # 0x19629e8
        (1416, "Front Dial 3", "前拨盘 3", _DIAL),  # 0x1962d30
        (1421, "Front Dial 4", "前拨盘 4", _DIAL),  # 0x1963078
        (1434, "Rear Dial", "后拨盘", _DIAL),  # 0x1963c80
        (1404, "Shutter Fine Tune", "快门微调", _ON_OFF),  # 0x198f650
        (1441, "Front Direction", "前拨盘方向", _DIRECTION),  # 0x1963548
        (1442, "Rear Direction", "后拨盘方向", _DIRECTION),  # 0x1963820
        (1258, "Focus Ring", "对焦环方向", [  # 0x18afd70
            (0, "Clockwise", "顺时针"), (1, "Counterclockwise", "逆时针"),
        ]),
        (1259, "Focus Response", "对焦环响应", [  # 0x18dee40
            (0, "Nonlinear", "非线性"), (1, "Linear", "线性"),
        ]),
        (2579, "Control Ring", "控制环", [  # 0x1912bf8
            (3, "White Balance", "白平衡"), (4, "Film Simulation", "胶片模拟"), (8, "Off", "关"),
        ]),
        (2287, "Aperture Ring A", "光圈环 A 档", [  # 0x195ad70
            (0, "Auto", "自动"), (1, "Command Dial", "指令拨盘"),
        ]),
    ]),
    ("Touch", "触摸", [
        # 0x198ff48. SET 0x2e78fac toggles shooting touch. It remains
        # reversible via the physical controls in the stock setup menu.
        (2290, "Shooting Touch", "拍摄触摸屏", _ON_OFF),
        (2291, "Double Tap", "双击", _ON_OFF),  # 0x19900d0
        (2292, "Touch Function", "触摸功能", _ON_OFF),  # 0x1990958
    ]),
]
