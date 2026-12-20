"""Build replacements for selected 1.14 GVFF vector paths, never raster assets."""

import json
import math
import os
import struct
from pathlib import Path

import horizontal
from design import design
from extract_icons import native_icons
from ffvg import BASE, COUNT, ENTRY, PATH, decode, verify_all
from PySide6.QtGui import QGuiApplication

ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "native/.build"


def encode(path, bounds, fields, stroke):
    left, top, _, _ = bounds
    commands = bytearray()
    coords = []
    i = 0
    first = None
    while i < path.elementCount():
        e = path.elementAt(i)
        if e.isMoveTo():
            commands.append(2)
            first = (e.x, e.y)
        elif e.isLineTo():
            if first == (e.x, e.y):
                commands.append(0)
                i += 1
                continue
            commands.append(4)
        elif e.isCurveTo():
            commands.append(12)
            for _ in range(2):
                coords.extend((left + e.x, top - e.y))
                i += 1
                e = path.elementAt(i)
        else:
            raise ValueError("Unexpected path element")
        coords.extend((left + e.x, top - e.y))
        i += 1
        if commands[-1] == 12 and first == (e.x, e.y):
            commands.append(0)
    if not commands or not all(map(math.isfinite, coords)):
        raise ValueError("Empty or non-finite geometry")
    values = list(fields)
    if stroke is not None:
        values[9] = stroke
    values[-2:] = [len(commands), len(coords) * 4]
    # The native loader rounds command bytes to the *next* full word.
    commands.extend(bytes(4 - len(commands) % 4))
    return PATH.pack(*values) + commands + struct.pack(f"<{len(coords)}f", *coords)


def replace(data, icon, changes):
    patches = {i: (path, width) for i, path, width in changes}
    if not patches or len(patches) != len(changes) or 0 in patches:
        raise ValueError("Bad path selection or changed native bounds")
    record = bytearray(data[icon.address : icon.paths[0].offset])
    for i, src in enumerate(icon.paths):
        if i not in patches:
            record.extend(data[src.offset : src.coord_offset + 4 * len(src.coords)])
            continue
        path, width = patches.pop(i)
        box = path.boundingRect()
        if (
            min(box.left(), box.top()) < -0.01
            or box.right() > icon.width + 0.01
            or box.bottom() > icon.height + 0.01
        ):
            raise ValueError(f"Path exceeds {icon.width}x{icon.height}: {box}")
        record.extend(encode(path, icon.bounds, src.fields, width))
    if patches:
        raise ValueError("Unexpected path indices")
    return record


def check_record(raw, icon, changes):
    # Re-read through the native table format, checking the original palette,
    # object extent and all unselected paths as well as the coordinate lengths.
    sample = bytearray(ENTRY.size)
    ENTRY.pack_into(sample, 0, icon.width, icon.height, icon.kind, len(sample))
    sample.extend(raw)
    new = decode(sample, BASE, table=0)
    if (
        new.end != len(sample)
        or new.bounds != icon.bounds
        or new.paints != icon.paints
        or new.gradients != icon.gradients
        or len(new.paths) != len(icon.paths)
    ):
        raise ValueError("Icon layout changed")
    for i, (a, b) in enumerate(zip(icon.paths, new.paths)):
        changed = (a.commands, a.coords, a.fields[9]) != (
            b.commands,
            b.coords,
            b.fields[9],
        )
        if changed != (i in changes) or a.fields[:9] != b.fields[:9]:
            raise ValueError(f"Unexpected geometry change at path {i}")

    return new


def encode_coords(coords):
    """Interleaved X/Y deltas in 1/64 units, signed using zigzag."""
    pair = [0, 0]
    out = bytearray()
    for i, value in enumerate(coords):
        n = round(value * 64)
        delta = n - pair[i & 1]
        pair[i & 1] = n
        code = 2 * abs(delta) - (delta < 0)
        if not -32768 <= n < 32768 or code >= 32768:
            raise ValueError("Path coordinate outside compact range")
        if code < 128:
            out.append(code)
        else:
            out.extend((128 | (code & 127), code >> 7))
    if len(out) & 1:
        out.append(0)  # Align the next path's uint16_t header.
    return out


def compact(new):
    """Reuse the native prefix and all paint attributes. Path coordinates and
    stroke widths use 1/64 units, expanded just before vgAppendPathData."""
    prefix = new.paths[1].offset - new.address
    if prefix % 4 or prefix > 192 * 4 or new.gradients or new.end - new.address > 4608:
        raise ValueError("Unsupported vector record")
    result = bytearray(struct.pack("<H", prefix // 4))
    for path in new.paths[1:]:
        result.extend(
            struct.pack(
                "<HHh", len(path.commands), len(path.coords), round(64 * path.fields[9])
            )
        )
        result.extend(path.commands)
        result.extend(bytes(4 - len(path.commands) % 4))
        result.extend(encode_coords(path.coords))
    return bytes(result)


def bake():
    stock = (ROOT / "sd/stock-114/ffboot.bin").read_bytes()
    print(verify_all(stock))
    buf = bytearray()
    expected = bytearray()
    rows = []
    offsets = {}
    workspace = 0
    for code, name in sorted(native_icons(stock).items()):
        if not BASE <= code < BASE + COUNT:
            continue
        icon = decode(stock, code)
        spec = design(name, icon)
        if spec is None:
            continue
        layer, changes = spec
        # The native HDR variants split their labels into several pieces.
        # Keep the original paint slots and use one compound foreground path.
        badge = name.startswith("ICO_HDR")
        if badge:
            icon = icon._replace(paths=icon.paths[:2])
        resize = name.startswith(("ICO_HOSEI_CUR3_", "ICO_HOSEI_BASE_3_"))
        if resize:
            icon = icon._replace(
                width=horizontal.WIDTH,
                height=horizontal.HEIGHT,
                bounds=(0.0, 0.0, float(horizontal.WIDTH), -float(horizontal.HEIGHT)),
            )
        try:
            raw = replace(stock, icon, changes)
            if badge:
                struct.pack_into("<I", raw, 20, len(icon.paths))
            if resize:
                struct.pack_into("<4f", raw, 40, *icon.bounds)
            indices = sorted(i for i, _, _ in changes)
            new = check_record(raw, icon, indices)
            if indices != list(range(1, len(icon.paths))):
                raise ValueError("Expected changed foreground paths")
            record = compact(new)
            # Independent host fixture for checking the final C-expanded record.
            for path in new.paths[1:]:
                struct.pack_into(
                    "<f",
                    raw,
                    path.offset - new.address + 36,
                    round(path.fields[9] * 64) / 64,
                )
                struct.pack_into(
                    f"<{len(path.coords)}f",
                    raw,
                    path.coord_offset - new.address,
                    *(round(v * 64) / 64 for v in path.coords),
                )
            expected.extend(struct.pack("<I", len(raw)))
            expected.extend(raw)
        except ValueError as error:
            raise ValueError(name) from error

        # 1.14 table kind 1 uses the caller's palette (constructor mode 2).
        # Table kind 2 keeps the embedded RGBA values (constructor mode 1).
        workspace = max(workspace, len(raw))
        if record not in offsets:
            offsets[record] = len(buf) // 2
            buf.extend(record)
        rows.append(
            {
                "id": code,
                "name": name,
                "original": icon.address,
                "offset": offsets[record],
                "layer": layer,
                "kind": 3 - icon.kind,
                "paths": indices,
            }
        )
    if not workspace or len(buf) > 2 * 65536:
        raise ValueError("Invalid vector table size")
    words = struct.unpack(f"<{len(buf) // 2}H", buf)
    workspace = (workspace + 7) & ~7
    header = [
        f"#define SHAPE_WORKSPACE {workspace}",
        "static const uint16_t geometry[]={",
    ]
    for i in range(0, len(words), 20):
        header.append(",".join(map(str, words[i : i + 20])) + ",")
    header.extend(["};", "static const struct Shape shapes[]={"])
    for item in rows:
        header.append(
            "    {{0x{id:x},0x{original:x},{offset},{layer},{kind}}}, /* {name} */".format(
                **item
            )
        )
    header.append("};")
    OUTPUT.mkdir(exist_ok=True)
    (OUTPUT / "live_expected.bin").write_bytes(expected)
    (OUTPUT / "live_shapes.h").write_text("\n".join(header) + "\n", encoding="ascii")
    (OUTPUT / "live_shapes.json").write_text(json.dumps(rows, indent=2) + "\n")
    print(
        f"{len(rows)} icon variants, {len(offsets)} shapes, {len(buf)} bytes, "
        f"{workspace} bytes workspace"
    )


if __name__ == "__main__":
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    app = QGuiApplication([])
    bake()
