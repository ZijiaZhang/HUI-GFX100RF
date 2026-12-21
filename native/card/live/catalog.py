"""Generate a compact bilingual index. Values are stock menu indices, not row numbers."""

from struct import unpack_from

from . import extra_controls, extra_display, extra_photo, extra_setup

GROUPS = (
    extra_photo.GROUPS
    + extra_controls.GROUPS[:2]
    + extra_display.GROUPS[:2]
    + extra_controls.GROUPS[2:5]
    + extra_display.GROUPS[2:5]
    + extra_controls.GROUPS[5:]
    + extra_display.GROUPS[5:]
    + extra_setup.GROUPS
)


def setting_style(key, values):
    """Choose a control at build time. Two named modes still use a wheel."""
    if key in (338, 360, 361, 1953, 1954, 1955):
        # Language, time zones and film stocks benefit from browsing by name.
        return "SETTING_LIST"
    if len(values) == 2:
        # The first UI row is the active one. Its stock index may be nonzero.
        names = tuple(en for _, en, _ in values)
        if names == ("On", "Off"):
            return "SETTING_SWITCH"
        if names in (("Include", "Exclude"), ("Show", "Hide")):
            return "SETTING_CHECK"
    return "SETTING_WHEEL"


def check_options(stock):
    """Match the complete index sequence, including holes and descending options."""
    items = {key: [i for i, *_ in values] for _, _, rows in GROUPS for key, _, _, values in rows}
    # The Q focus pickers use dedicated icons. Check their readback order as well.
    items.update({2088: [2, 3, 0, 7], 1701: list(range(5)), 1723: [0, 1, 2, 3, 4, 5, 7]})
    # The three custom AF-C fields are selected indirectly by the active
    # preset. They have per-preset dispatch entries instead of ordinary lists.
    for key, limit in ((2115, 5), (2124, 3), (2133, 3)):
        ptr = unpack_from("<Q", stock, 0x1C6F228 + 8 * key)[0]
        values = [unpack_from("<I", stock, ptr + i * 16)[0] for i in range(limit + 1)]
        if values != [*reversed(range(limit)), 65535] or items.pop(key) != list(range(limit)):
            raise ValueError(f"Unexpected AF-C mapping {key}")
    for pos in range(0x1860000, 0x1A40000, 8):
        key = unpack_from("<I", stock, pos + 8)[0]
        if key not in items:
            continue
        indices, labels = unpack_from("<QQ", stock, pos + 32)
        if not all(0x1850000 <= v < 0x1A70000 and not v % 8 for v in (indices, labels)):
            continue
        expected = [*items[key], 0x7FFFFFFE]
        if all(unpack_from("<I", stock, indices + 16 * i)[0] == v for i, v in enumerate(expected)):
            del items[key]
    if items:
        raise ValueError(f"Unexpected stock setting indices {sorted(items)}")


def bake(label, output):
    names = {}

    def caption(en, zh):
        if not en or not zh:
            raise ValueError("Expected a bilingual caption")
        return names.setdefault((en, zh), len(names))

    def table(prefix, records):
        return [
            f"extern const struct {prefix}[{len(records)}];",
            "#ifdef GFX_CATALOG_DATA",
            f"const struct {prefix}[] = {{",
            *("    {" + ",".join(map(str, r)) + "}," for r in records),
            "};",
            "#endif",
        ]

    groups, settings, options = [], [], []
    keys, starts = set(), {}
    caption("Settings", "更多设置")
    caption("Unavailable", "暂不可用")
    caption("Not applied", "未应用")
    sections = {
        "Flash": ("Flash Settings", "闪光设置"),
        "Autofocus": ("Advanced Autofocus", "高级自动对焦"),
        "Manual Focus": ("Focus Assist", "对焦辅助"),
        "Power": ("Power Saving", "节电设置"),
        "Touch": ("Touch Settings", "触摸设置"),
    }
    for en, zh, rows in GROUPS:
        if not 1 <= len(rows) <= 16:
            raise ValueError(en)
        groups.append((caption(*sections.get(en, (en, zh))), len(settings), len(rows)))
        for key, english, chinese, values in rows:
            if key in keys or not 0 < key < 65536 or not 1 < len(values) <= 255:
                raise ValueError((key, english))
            keys.add(key)
            if len({i for i, *_ in values}) != len(values):
                raise ValueError(f"Duplicate option in {english}")
            choices = tuple((i, caption(e, z)) for i, e, z in values)
            if choices not in starts:
                starts[choices] = len(options)
                options.extend(choices)
            style = setting_style(key, values)
            settings.append((caption(english, chinese), starts[choices], len(values), style, key))
    if max(len(groups), len(settings), len(options), len(names), *(v[0] for v in options)) >= 65535:
        raise ValueError("Settings index overflow")
    if min(v[0] for v in options) < 0:
        raise ValueError("Invalid stock parameter")
    from PySide6.QtGui import QFontMetricsF
    from skin import font

    # Share the existing category and wheel alphabets. The compact face
    # is reserved for section headings and unusually long choices.
    metrics = QFontMetricsF(font(48, 600))
    widths = {i: sum(round(metrics.horizontalAdvance(c)) for c in en) + 8
              for (en, _), i in names.items()}
    sections_in_place = {groups[i][0] for i in (0, 1, 2, 4, 5, 9, 16)}
    headers = {g[0] for g in groups} - sections_in_place
    small = {0, 1, 2, *sections_in_place}
    for title, start, count, style, _ in settings:
        if style in ("SETTING_CHECK", "SETTING_SWITCH"):
            continue
        for _, value in options[start:start+count]:
            if widths[title] + widths[value] > 850 or widths[value] > 616:
                small.add(value)
            if widths[title] + widths[value]*0.7 > 875:
                small.add(title)
    for (en, zh), index in names.items():
        label(f"D_SETTING_{index}", en, 39 if index in headers else 33 if index in small else 48,
              350 if index in small or index in headers else 600, latin=False)
        compact = index in sections_in_place or (index in small and len(zh) > 9)
        label(f"D_SETTING_ZH_{index}", zh, 27 if compact else 39,
              500 if compact else 600, latin=False)
    for lang, suffix in ((0, "_EN"), (1, "")):
        for i, group in enumerate(GROUPS):
            title = ("Touch Settings", "触摸设置")[lang] if i == 19 else group[lang]
            label(f"D_LINK{suffix}_{i}", title, 39 if lang else 48, 600, latin=False)
    # Only the wheel's active band needs the enlarged alphabet.
    captions = list(names)
    active = {value for _, start, count, style, _ in settings if style == "SETTING_WHEEL"
              for _, value in options[start:start+count] if widths[value] < 455}
    for i, (_, index) in enumerate(options):
        en, zh = captions[index]
        large = index in active and index not in small
        label(f"D_MAG_EN_{i}", en, 62 if large else 33 if index in small else 48,
              350 if large or index in small else 600, latin=False)
        if en == zh:
            label(f"D_MAG_{i}", zh, 62 if large else 39, 350 if large else 600, latin=False)
        else:
            compact = index in small and len(zh) > 9
            label(f"D_MAG_{i}", zh, 27 if compact else 39, 500 if compact else 600, latin=False)
    lines = [
        "/* Generated from the verified GFX100RF 1.14 option lists. */",
        "#ifndef GFX_CATALOG_TABLES",
        "#define GFX_CATALOG_TABLES",
        "enum SettingStyle { SETTING_SWITCH, SETTING_CHECK, SETTING_WHEEL, SETTING_LIST };",
        "struct SettingGroup { uint16_t label, first, count; };",
        "struct SettingItem { uint16_t label, first; uint8_t count, style; uint16_t key; };",
        "struct SettingOption { uint16_t index, label; };",
        *table("SettingGroup setting_groups", groups),
        *table("SettingItem setting_items", settings),
        *table("SettingOption setting_options", options),
        "enum { SETTING_GROUPS = sizeof setting_groups/sizeof *setting_groups,",
        "       SETTING_ITEMS = sizeof setting_items/sizeof *setting_items };",
        "#endif",
    ]
    output.write_text("\n".join(lines) + "\n", encoding="ascii")
