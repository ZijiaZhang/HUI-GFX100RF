"""Build the GFX100RF photo display firmware for SD startup with FujiMod."""

import csv
import hashlib
import json
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

if __package__:
    from . import stock_media
else:
    import stock_media

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]

START = 0xF08000
SIZE = 0xF41000 - START
FONT_TAIL = 0x660000
FONT_END = 0x678000
LIVE_PARTS = (
    # Post-direction command events and the gated rear-dial switch.
    (".live_rear_press", 0x14ec640, "2013fe97"),
    (".live_turn_0", 0x14f0434, "f8fcff97"),
    (".live_turn_1", 0x14f0470, "e9fcff97"),
    (".live_turn_2", 0x14f048c, "e2fcff97"),
    (".live_turn_3", 0x14f04a0, "ddfcff97"),
    (".live_turn_4", 0x14f04c8, "d3fcff97"),
    (".live_turn_5", 0x14f0504, "c4fcff97"),
    (".live_turn_6", 0x14f051c, "befcff97"),
    (".live_turn_7", 0x14f0530, "b9fcff97"),
    (".live_turn_8", 0x14f18b8, "d7f7ff97"),
    (".live_disp", 0x14EC7D4, "13505879"),
    (".live_menu_ok", 0x14EC8FC, "13505879"),
    (".live_grid", 0x13A50EC, "00f85e39"),
    (".live_hist", 0x13A5188, "00045f39"),
    (".live_dist", 0x13A51EC, "000c5f39"),
    (".live_switch", 0x14ED554, "5b0ffe97"),
    (".live_icon", 0x1564AA0, "15f6ff97"),
    (".live_list", 0x155F070, "d5070094"),
    (".live_frame", 0x1565170, "70faff97"),
)
OSD_UNIT = "11434b97a6518fcf68cc4a0cecc84d6d456af22e053a8019401cb51dd309d879"
PARTS = (
    (".compose", 0x1519970, "0215ae97"),
    (".refresh", 0x155FD78, "c0035fd6"),
    (".paint", 0x15658B4, "611240f9"),
    (".tap", 0x14FD1D0, "fd7bbea9"),
    (".iris", 0x14ECB98, "33485879"),
    (".comp", 0x14ECEE8, "333c5879"),
    (".speed", 0x14EE104, "15385879"),
    (".gain", 0x14EE15C, "15345879"),
)
UPDATE = "414a5ddec3c858c24e0193f0a1c0e7720b95dc6f7d47422b60030c06a165db84"


def check(value, message):
    if not value:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write_dial_header(assets):
    """Generate the dial header from the three columns the controls use."""
    with (HERE / "dial_ranges.csv").open(encoding="utf-8") as f:
        rows = list(csv.reader(f))[1:]
    lines = ["struct Interval { unsigned short lo, hi; };"]
    for key, n in [("SS", 16), ("ISO", 23), ("F", 18), ("EV", 20)]:
        intervals = [(int(r[1]), int(r[2])) for r in rows if r[0] == key]
        check(
            len(intervals) == n and all(99 < a <= b <= 4095 for a, b in intervals),
            "Unexpected dial ranges",
        )
        lines.append(
            f"static const struct Interval table_{key}[] = {{"
            + ",".join(f"{{{a},{b}}}" for a, b in intervals)
            + "};"
        )
    (assets / "ring_table.h").write_text("\n".join(lines) + "\n")


def build(*, live_preview=False, export_live=None):
    if export_live is not None:
        check(live_preview, "--export-live requires --live-preview")
        check(not export_live.exists(), "Choose a new directory for release assets")
    work = Path(os.environ.get("GFX_BUILD", Path.home() / "hui-gfx100rf-b2")) / "fujimod"
    builder = work / "target/release/fujimod-sd-card"
    dat = ROOT / "firmware/GXUP0008.DAT"
    check(dat.is_file(), "Place GXUP0008.DAT for GFX100RF 1.14 in firmware/")
    check(builder.is_file(), "Run bash native/prepare.sh to build the SD tool")
    check(sha(dat.read_bytes()) == UPDATE, "Expected GFX100RF 1.14")
    base = stock_media.prepare(builder, dat)
    stock = (base / "ffboot.bin").read_bytes()
    check(
        sha(stock[0x1565828:0x1565AB4]) == OSD_UNIT, "GFX100RF display adapter mismatch"
    )
    parts = PARTS + LIVE_PARTS if live_preview else PARTS
    check(not any(stock[START : START + SIZE]), "Reserved display area occupied")
    assets = ROOT / "native/.build"
    assets.mkdir(parents=True, exist_ok=True)
    write_dial_header(assets)
    python = ROOT / ".venv/Scripts/python.exe"
    python = python if python.is_file() else Path(sys.executable)
    font_env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    if python.suffix.lower() == ".exe":
        # WSL does not automatically pass Linux environment variables to Qt on Windows.
        shared = [v for v in font_env.get("WSLENV", "").split(":")
                  if v and v.partition("/")[0] != "QT_QPA_PLATFORM"]
        font_env["WSLENV"] = ":".join([*shared, "QT_QPA_PLATFORM/w"])
    subprocess.run(
        [python, "-B", "native/bake.py", "--card", *(["--live"] if live_preview else [])],
        cwd=ROOT,
        check=True,
        env=font_env,
        stdout=subprocess.PIPE,
    )
    with tempfile.TemporaryDirectory(prefix=".gfx-lcd-", dir=ROOT / "sd") as directory:
        d = Path(directory)

        def run(*args):
            subprocess.run(args, cwd=d, check=True)

        cc = [
            "clang",
            "-target",
            "aarch64-none-elf",
            "-mcpu=cortex-a53",
            "-mgeneral-regs-only",
            "-ffreestanding",
            "-fno-stack-protector",
            "-fno-builtin",
            "-ffunction-sections",
            "-fdata-sections",
            "-fno-pic",
            "-Os",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-I",
            HERE.parent,
            "-I",
            assets,
            "-DGFX_CAMERA_OSD",
            "-c",
        ]
        units = [
            HERE / "display.S",
            HERE / "camera.c",
            HERE / "dashboard.c",
            HERE / "controls.c",
        ]
        if live_preview:
            if __package__:
                from .live.catalog import check_options
            else:
                from live.catalog import check_options

            check_options(stock)
            packed = assets / "live"
            packed.mkdir(exist_ok=True)
            subprocess.run(
                [sys.executable, "-B", HERE / "live/compact_masks.py",
                 assets / "dashboard_assets.h", packed / "dashboard_assets.h"], check=True
            )
            cc[1:1] = ["-I", packed]
            subprocess.run(
                [python, "-B", "native/card/live/bake_icons.py"],
                cwd=ROOT,
                check=True,
                env=font_env,
            )
            units += [
                HERE / "live" / name
                for name in (
                    "icons.c",
                    "input.c",
                    "entry.S",
                    "layout.c",
                    "frame.c",
                    "frame_entry.S",
                )
            ]
            cc.append("-DGFX_LIVE_PREVIEW")
            cc[cc.index("-Os")] = "-Oz"
        run(*cc, *units)
        run(
            "ld.lld",
            "-m",
            "aarch64elf",
            "--no-undefined",
            "--gc-sections",
            "--build-id=none",
            "-T",
            HERE / "display.ld",
            "-o",
            "screen.elf",
            *[u.stem + ".o" for u in units],
        )
        run(
            "llvm-objcopy-18",
            "-O",
            "binary",
            *["--remove-section=" + k for k, _, _ in parts],
            "--remove-section=.catalog",
            "screen.elf",
            "screen.bin",
        )
        data = (d / "screen.bin").read_bytes()
        check(0 < len(data) <= SIZE, "Invalid screen application length")
        data = data.ljust(SIZE, b"\0")
        (d / "screen.img").write_bytes(data)
        expected = bytearray(stock)
        expected[START : START + SIZE] = data
        edits = []
        for section, at, original in parts:
            run(
                "llvm-objcopy-18",
                "-O",
                "binary",
                "--only-section=" + section,
                "screen.elf",
                "adapter.bin",
            )
            replacement = (d / "adapter.bin").read_bytes()
            check(
                len(replacement) == 4 and stock[at : at + 4].hex() == original,
                "Unexpected display or input adapter",
            )
            edits.append(
                {
                    "address": at,
                    "old": struct.unpack_from("<I", stock, at)[0],
                    "new": int.from_bytes(replacement, "little"),
                    "what": "GFX LCD " + section,
                }
            )
            expected[at : at + 4] = replacement
        spec = {
            "regions": [
                {
                    "name": "GFX control panel",
                    "address": START,
                    "size": len(data),
                    "file": "screen.img",
                    "sha256": sha(data),
                }
            ],
            "edits": edits,
        }
        if live_preview:
            # Stay beyond the six runtime buffers following the kernel BSS
            # and before the next initialized segment of this 1.14 image.
            check(struct.unpack_from("<QQ", stock, 0x40068) == (0x9F2C0, 0x468D40)
                  and struct.unpack_from("<Q", stock, 0x40098)[0] == 0x681000
                  and not any(stock[FONT_TAIL:FONT_END]), "Unexpected LCD glyph layout")
            run("llvm-objcopy-18", "-O", "binary", "--only-section=.catalog",
                "screen.elf", "catalog.img")
            tail = (d / "catalog.img").read_bytes()
            check(0 < len(tail) <= FONT_END - FONT_TAIL, "Invalid font tail length")
            spec["regions"].append(
                {
                    "name": "LCD glyphs",
                    "address": FONT_TAIL,
                    "size": len(tail),
                    "file": "catalog.img",
                    "sha256": sha(tail),
                }
            )
            expected[FONT_TAIL:FONT_TAIL + len(tail)] = tail
        (d / "display.json").write_text(json.dumps(spec))
        output = d / "built"
        subprocess.run(
            [
                builder,
                "sd-boot-v1-startup",
                "gfx100rf-114",
                dat,
                output,
                "--ram-overlay",
                d / "display.json",
            ],
            cwd=work,
            stdout=subprocess.PIPE,
            check=True,
        )
        check(
            (output / "ffboot.bin").read_bytes() == expected,
            "Unexpected change outside the screen application",
        )
        card = d / "card"
        card.mkdir()
        report = {}
        for name in stock_media.FILES:
            path = card / name
            (output / name).rename(path)
            report[name] = sha(path.read_bytes())
        final = ROOT / "sd" / ("lcd-114-" + report["ffboot.bin"][:12])
        if final.exists():
            check(
                {f.name: sha(f.read_bytes()) for f in final.iterdir()} == report,
                "Card differs from expected files",
            )
        else:
            card.rename(final)
        elf_name = "live-preview.elf" if live_preview else "screen.elf"
        (assets / elf_name).write_bytes((d / "screen.elf").read_bytes())
        if export_live is not None:
            # Export only the custom UI. The user supplies the factory DAT locally.
            profile = HERE / "live/profile.json"
            check(report == json.loads(profile.read_bytes()), "Unreviewed Live build")
            export_live.mkdir(parents=True)
            for name in ("screen.img", "catalog.img", "display.json"):
                (export_live / name).write_bytes((d / name).read_bytes())
            (export_live / "profile.json").write_bytes(profile.read_bytes())
        print(final)
        print(json.dumps(report))
        return final


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--live-preview",
        action="store_true",
        help="Replace native stills LCD icon paths",
    )
    parser.add_argument(
        "--export-live", type=Path, metavar="DIR",
        help="Export verified Live UI files for the offline card generator",
    )
    args = parser.parse_args()
    build(live_preview=args.live_preview, export_live=args.export_live)
