"""Check compound contour orientation and separation using vector geometry."""

import os
import unittest

from design import design
from extract_icons import native_icons
from ffvg import decode
from PySide6.QtGui import QGuiApplication


def winding(path):
    # Signed areas, one per subpath. With the stock nonzero fill rule,
    # a cutout must wind opposite to the surrounding contour.
    areas = []
    for poly in path.toSubpathPolygons():
        pts = list(poly)
        area = sum(
            b.y() * a.x() - a.y() * b.x() for a, b in zip(pts, pts[1:] + pts[:1])
        )
        areas.append(1 if area > 0 else -1 if area < 0 else 0)
    return areas


class MaskPackingTests(unittest.TestCase):
    def test_token_costs(self):
        from compact_masks import codebook, decode, encode, optimal_tokens, tokens

        # Short references can cost more than literals. Exercise overlapping
        # runs, the long length byte, distant references and escaped bytes.
        short = b"ABABXABBABABAABABAABAB"
        for raw in (short, bytes(550), bytes(range(256)) * 6):
            greedy = list(tokens(raw))
            seed, _ = codebook([greedy])
            chosen = list(optimal_tokens(raw, seed))
            book, table = codebook([chosen])
            block = encode(len(raw), chosen, book)
            self.assertEqual(decode(block, table), raw)
            if raw == short:
                self.assertLess(len(block), len(encode(len(raw), greedy, seed)))


class LiveDesignTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
        cls.app = QGuiApplication.instance() or QGuiApplication([])
        from bake_icons import ROOT

        cls.data = (ROOT / "sd/stock-114/ffboot.bin").read_bytes()
        cls.ids = {v: k for k, v in native_icons(cls.data).items()}

    def drawing(self, name):
        result = design(name, decode(self.data, self.ids[name]))
        self.assertIsNotNone(result, name)
        return result[1][0][1]

    def test_focus_badge(self):
        # The white badge encloses cut-out AF, then C/S is drawn outside it.
        for mode in ("AF_C", "AF_S"):
            signs = winding(self.drawing(f"ICO_{mode}_OL"))
            self.assertEqual(signs[:4], [1, -1, 1, -1])
            self.assertEqual(signs[-1], 1)

    def test_stock_status_ids(self):
        # These are the UI badges discarded by the Live traversal. Never
        # include the separate focus/face indicators or connection errors.
        ids = {v - 0xFF000000: k for k, v in self.ids.items()}
        self.assertEqual(ids[0x5D5], "ICO_CONNECTION_BT_OL")
        self.assertEqual(ids[0x5DB], "ICO_CONNECTION_SPHONE_NG_OL")
        self.assertEqual(ids[0x748], "ICO_STYPE_ELEC_MECHA")
        self.assertEqual(
            {i for i, name in ids.items() if name.startswith("ICO_STYPE_")},
            {0x745, *range(0x747, 0x74D), 0x9A2, 0x9A3},
        )
        self.assertEqual(
            [ids[i] for i in range(0x557, 0x55A)],
            [f"ICO_EYE_AF_{side}_OL" for side in ("AUTO", "RIGHT", "LEFT")],
        )
        self.assertEqual(ids[0x55A], "ICO_FACE_OL")
        self.assertEqual(ids[0x596], "ICO_FOCUS_SEARCH_MARK_OL")
        self.assertEqual(ids[0x597], "ICO_FOCUS_MARK_OL")
        self.assertEqual(
            [ids[i] for i in (0x6D0, 0x6D1, 0x6D2, 0x784)],
            [f"ICO_TIMER_{n}_OL" for n in (10, 5, 3, 2)],
        )
        self.assertEqual(ids[0xA4E], "ICO_TIMER_INTERVAL_OL")
        self.assertTrue(all(ids[i].startswith("ICO_RENSYA_") for i in range(0x519, 0x526)))
        self.assertTrue(all(ids[i].startswith("ICO_AEBKT_COUNT_") for i in range(0x526, 0x52F)))
        self.assertEqual(
            [ids[i] for i in range(0x52F, 0x534)],
            [
                "ICO_ISO_BRACKET_K", "ICO_COLOR_MODE_K", "ICO_WB_BRACKET_K",
                "ICO_DR_BRACKET_K", "ICO_FOCUSBKT_K",
            ],
        )
        self.assertEqual(ids[0x694], "ICO_SUIJYUN_BAR")
        self.assertEqual(
            [ids[i] for i in range(0x695, 0x69D)],
            [f"ICO_3DLEVELGAUGE_{axis}_C{i}" for axis in ("ROTATION", "TILT") for i in range(1, 5)],
        )
        self.assertEqual(ids[0x5CF], "ICO_HEIF_OL")

    def test_auto_wb_format_variants_share_one_vector(self):
        from bake_icons import check_record, compact, replace

        aliases = {0x7F: "ICO_RAW_OL"}
        for base, kind in ((0x7C, "PIXEL"), (0xAC, "PIXEL_RAW"), (0x5C5, "PIXEL_RAWOFF")):
            for i, size in enumerate("LMS"):
                aliases[base + i] = f"ICO_{kind}_{size}_OL"
        records = set()
        for key, name in aliases.items():
            with self.subTest(name=name):
                self.assertEqual(self.ids[name], 0xFF000000 + key)
                icon = decode(self.data, self.ids[name])
                layer, changes = design(name, icon)
                self.assertEqual((layer, icon.width, icon.height, icon.kind), (11, 36, 36, 1))
                raw = replace(self.data, icon, changes)
                records.add(compact(check_record(raw, icon, [1])))
        self.assertEqual(len(records), 1)

    def test_vector_delta_boundaries(self):
        from bake_icons import encode_coords

        # Independent axes, both one-byte extrema and one step beyond them.
        self.assertEqual(
            encode_coords([63 / 64, -1, 127 / 64, -129 / 64]),
            bytes([126, 127, 128, 1, 129, 1]),
        )
        self.assertEqual(encode_coords([64 / 64, 0]), bytes([128, 1, 0, 0]))
        with self.assertRaises(ValueError):
            encode_coords([256, 0])

    def test_phrase_codes(self):
        from compact_masks import pack_phrases

        for tail in range(4):
            seq = [1, 0, 511, 1023, *range(1, tail + 1), 0]
            bits = int.from_bytes(pack_phrases(seq), "little")
            self.assertEqual([bits >> (10 * i) & 1023 for i in range(len(seq))], seq)
        for bad in ([], [3], [-1, 0], [1024, 0]):
            with self.assertRaises(ValueError):
                pack_phrases(bad)
        for tail in range(8):
            seq = [1, 0, 511, 1023, 1024, 2047, 77, *range(1, tail + 1), 0]
            bits = int.from_bytes(pack_phrases(seq, 11), "little")
            self.assertEqual([bits >> (11 * i) & 2047 for i in range(len(seq))], seq)
        with self.assertRaises(ValueError):
            pack_phrases([2048, 0], 11)

    def test_captions(self):
        self.assertEqual(len(winding(self.drawing("ICO_SD1_ON_OL"))), 2)
        self.assertEqual(len(winding(self.drawing("ICO_FNUM_OL"))), 2)
        for name in ("ICO_SS_OL", "ICO_DR100_OL", "ICO_TOUCH_BTN_TOUCHAREA_N_C2_32"):
            self.assertIsNone(design(name, decode(self.data, self.ids[name])))

    def test_auto_iso_banks(self):
        from bake_icons import check_record, compact, replace

        badges = []
        for bank in (1, 2, 3):
            name = f"ICO_ISO_AUTO{bank}_OL"
            code = self.ids[name]
            self.assertEqual(code, 0xFF000679 + bank)
            icon = decode(self.data, code)
            layer, changes = design(name, icon)
            self.assertEqual(layer, 9)
            path = changes[0][1]
            self.assertEqual(winding(path)[0], 1)
            self.assertNotIn(path, badges)
            badges.append(path)
            raw = replace(self.data, icon, changes)
            self.assertTrue(compact(check_record(raw, icon, [1])))

    def test_compensation_positions(self):
        base = self.drawing("ICO_HOSEI_BASE_3_LCD_OL")
        ticks = base.toSubpathPolygons()
        self.assertEqual(len(ticks), 19)
        for stop in range(1, 20):
            pointer = self.drawing(f"ICO_HOSEI_CUR3_{stop}_LCD_OL")
            self.assertEqual(
                pointer.elementAt(0).x, ticks[19 - stop].boundingRect().center().x()
            )
            self.assertTrue(
                0
                <= pointer.boundingRect().left()
                < pointer.boundingRect().right()
                <= 216
            )
            self.assertLessEqual(pointer.boundingRect().bottom(), 40)


if __name__ == "__main__":
    unittest.main()
