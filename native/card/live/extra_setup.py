"""GFX100RF 1.14 photo setup choices, in the body's display order.

The addresses below refer to the menu descriptors in stock-114/ffboot.bin.
Each descriptor contains its UI_SETP key at +8, the option table at +32
and the label table at +40. The first word of each 16-byte option record
is the index for stock_param_allowed/set. The end marker is 0x7ffffffe.
The matching 96-byte label records have message IDs at +8 and +16.
The debug names come from the MSG_* entries at 0x1264ca0 + 12 * id.

The stock setter at 0x2e6ef40 and getter at 0x2e7cc24 translate between
indices and saved values. The underlying write and read dispatch tables
at 0x1849c2c and 0x184d8d4 use key - 1. Both access the same saved byte
for each setting, including the component keys of 506 and 515. Check
0x2e83fa4 for permission and verify the result through the getter.
"""

# 0x197d440. Regional restrictions are checked by 0x2e94ee0. The body
# maps language indices 1, 6, 7 to stored locales 1, 5, 6 via 0x18615d8.
# The remaining body languages use the English Live labels.
_LANGUAGES = [
    (1, "English", "英语"),
    (2, "French", "法语"),
    (3, "German", "德语"),
    (4, "Spanish", "西班牙语"),
    (10, "Portuguese", "葡萄牙语"),
    (5, "Italian", "意大利语"),
    (11, "Dutch", "荷兰语"),
    (9, "Russian", "俄语"),
    (22, "Arabic", "阿拉伯语"),
    (6, "Chinese (Simplified)", "简体中文"),
    (7, "Chinese (Traditional)", "繁体中文"),
    (8, "Korean", "韩语"),
    (0, "Japanese", "日语"),
    (12, "Turkish", "土耳其语"),
    (19, "Danish", "丹麦语"),
    (18, "Norwegian", "挪威语"),
    (16, "Swedish", "瑞典语"),
    (20, "Finnish", "芬兰语"),
    (15, "Polish", "波兰语"),
    (14, "Hungarian", "匈牙利语"),
    (13, "Czech", "捷克语"),
    (21, "Slovak", "斯洛伐克语"),
    (25, "Ukrainian", "乌克兰语"),
    (23, "Lithuanian", "立陶宛语"),
    (24, "Greek", "希腊语"),
    (17, "Thai", "泰语"),
    (26, "Persian", "波斯语"),
    (27, "Indonesian", "印度尼西亚语"),
    (28, "Romanian", "罗马尼亚语"),
    (29, "Vietnamese", "越南语"),
    (30, "Hebrew", "希伯来语"),
    (31, "Latvian", "拉脱维亚语"),
    (32, "Bulgarian", "保加利亚语"),
    (33, "Serbian", "塞尔维亚语"),
    (34, "Kazakh", "哈萨克语"),
]

# 0x195d7e0 and 0x1998410 display offsets from west to east. SET at
# 0x141fa5c uses raw indices in the opposite order, resolving the sign,
# hours and minutes at 0x19a5148. GET at 0x141fb10 reverses the lookup
# through 0x19a5310. All 38 offsets round-trip through the two tables.
_UTC = (
    "+14:00", "+13:00", "+12:45", "+12:00", "+11:00", "+10:30", "+10:00", "+09:30",
    "+09:00", "+08:45", "+08:00", "+07:00", "+06:30", "+06:00", "+05:45", "+05:30",
    "+05:00", "+04:30", "+04:00", "+03:30", "+03:00", "+02:00", "+01:00", "+00:00",
    "-01:00", "-02:00", "-03:00", "-03:30", "-04:00", "-05:00", "-06:00", "-07:00",
    "-08:00", "-09:00", "-09:30", "-10:00", "-11:00", "-12:00",
)
_ZONES = [(i, "UTC" + _UTC[i], "UTC" + _UTC[i]) for i in reversed(range(len(_UTC)))]

_ON_OFF = [(0, "On", "开"), (1, "Off", "关")]

GROUPS = [
    (
        "User",
        "用户设置",
        [
            (360, "Home Time Zone", "家乡时区", _ZONES),
            # 0x195c660 and 0x1997290. Both use the time update at 0x2e75f40.
            (368, "Home Daylight Saving", "家乡夏令时", _ON_OFF),
            # 0x1965490. Table 0x1857208 stores 0, 2, 1 in this order.
            # 0x124fc74 names the stored formats YYMMDD, MMDDYY, DDMMYY.
            (346, "Date Format", "日期格式", [
                (0, "Y/M/D", "年/月/日"),
                (1, "D/M/Y", "日/月/年"),
                (2, "M/D/Y", "月/日/年"),
            ]),
            # 0x19685c8. MSG_OTHER_DATETIME_24H and _12H.
            (370, "Time Format", "时间格式", [(0, "24 h", "24 小时"), (1, "12 h", "12 小时")]),
            # 0x1996fb8. The WORLDSELECT setter also updates the camera clock.
            (352, "Time Difference", "时差", [(0, "Home", "家乡"), (1, "Local", "当地")]),
            (361, "Local Time Zone", "当地时区", _ZONES),
            (369, "Local Daylight Saving", "当地夏令时", _ON_OFF),
            (338, "Language", "语言", _LANGUAGES),
        ],
    ),
    (
        "Save Data",
        "保存数据",
        [
            # 0x196cdf8. FRAME_NO_MEM is a policy for future cards.
            # Index 1 maps to BKUP_FRAME_NO_MEM_CONSECUTIVE (0x124f900).
            (13, "Frame Numbering", "文件编号", [(1, "Continuous", "连续"), (0, "Renew", "重新编号")]),
            # 0x198f068. The setter at 0x2e797b8 handles the stills mode.
            (277, "Card Slot Setting", "双卡记录方式", [
                (0, "Sequential", "顺序"),
                (1, "Backup", "备份"),
                (2, "Separate", "分开记录"),
            ]),
            # 0x198f0a0 exposes only these two slots. 0x2e941b8 checks
            # sequential mode, available cards and the current media state.
            (281, "First Slot", "优先卡槽", [(0, "Slot 1", "卡槽 1"), (1, "Slot 2", "卡槽 2")]),
            # 0x1972c78. SET 0x2e7a84c refuses On without an IPTC profile.
            (1577, "Embed IPTC", "嵌入 IPTC", _ON_OFF),
            # 0x198a950. Only GPS_SET indices 1 and 2 appear on this body.
            (381, "Geotagging", "地理标记", [(1, "On", "开"), (2, "Off", "关")]),
        ],
    ),
    (
        "Connection",
        "连接设置",
        [
            # 0x1883e28, 0x1885980 and 0x1885c90. These are preferences
            # for existing pairings. No pairing or upload actions here.
            (1145, "Bluetooth", "蓝牙", _ON_OFF),
            (1154, "Phone Location Sync", "手机位置同步", [(1, "On", "开"), (3, "Off", "关")]),
            (1156, "Connect When Off", "关机时保持连接", _ON_OFF),
            # 0x1884330. SET 0x2e79c90 and GET 0x2e83e34 handle the
            # resize switch and rate together using keys 513 and 514.
            (515, "Resize for Phone", "手机传输尺寸", [
                (3, "12 MP", "1200 万像素"),
                (2, "6 MP", "600 万像素"),
                (0, "Off", "关"),
            ]),
            # 0x1883178. Airplane Mode uses the opposite order to Bluetooth.
            (3326, "Airplane Mode", "飞行模式", [(1, "On", "开"), (0, "Off", "关")]),
            # 0x18917d0. SET 0x2e7a59c and GET 0x2e821f0 map these
            # indices to key 3285. Mode 1 has no entry on this model.
            (506, "Connection Mode", "连接模式", [
                (0, "USB Card Reader", "USB 读卡器"),
                (2, "USB Webcam", "USB 摄像头"),
                (3, "USB Tether Auto", "USB 联机自动"),
                (4, "USB Tether Fixed (no SD by default)", "USB 固定联机（默认不存卡）"),
                (5, "Wireless Tether Fixed", "无线联机固定"),
                (6, "USB RAW / Backup", "USB RAW 转换与备份"),
            ]),
            # 0x1899de8. 0x2e963bc also checks the parent menu permission.
            (3334, "USB Power / Data", "USB 供电与通信", [
                (0, "Auto", "自动"),
                (1, "Power Only", "仅供电"),
                (2, "Data Only", "仅通信"),
            ]),
        ],
    ),
]
