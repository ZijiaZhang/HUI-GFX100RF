"""Check the control types and row semantics of the GFX100RF 1.14 catalog."""

import unittest
from collections import Counter

if __package__:
    from .catalog import GROUPS, setting_style
else:
    import sys
    from pathlib import Path

    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from card.live.catalog import GROUPS, setting_style


class CatalogTests(unittest.TestCase):
    def test_control_types(self):
        styles = Counter()
        lists = set()
        for _, _, rows in GROUPS:
            for key, name, _, values in rows:
                with self.subTest(key=key, name=name):
                    style = setting_style(key, values)
                    styles[style] += 1
                    if style == "SETTING_LIST":
                        lists.add(key)
                    elif style == "SETTING_SWITCH":
                        self.assertEqual([zh for _, _, zh in values], ["开", "关"])
                    elif style == "SETTING_CHECK":
                        self.assertIn(
                            [zh for _, _, zh in values],
                            (["显示", "隐藏"], ["选中", "不选"]),
                        )
        self.assertEqual(lists, {338, 360, 361, 1953, 1954, 1955})
        self.assertEqual(
            styles,
            {"SETTING_SWITCH": 36, "SETTING_CHECK": 86, "SETTING_WHEEL": 96, "SETTING_LIST": 6},
        )

    def test_named_pairs_and_numeric_ranges(self):
        entries = {k: v for _, _, rows in GROUPS for k, _, _, v in rows}
        # JPEG/HEIF, color space and Flash/Off are named choices. Long
        # ordered numeric scales also use wheels, even at 37 positions.
        for key in (2427, 268, 3105, 1962, 1965, 3120, 3121):
            self.assertEqual(setting_style(key, entries[key]), "SETTING_WHEEL")
        # The enabled row is first, even on reversed and sparse native lists.
        for key, indices in ((3326, [1, 0]), (382, [0, 3]), (381, [1, 2]), (1154, [1, 3])):
            self.assertEqual(setting_style(key, entries[key]), "SETTING_SWITCH")
            self.assertEqual([i for i, _, _ in entries[key]], indices)


if __name__ == "__main__":
    unittest.main()
