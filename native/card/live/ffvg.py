"""Read-only GFX100RF 1.14 stock FFVG icon resource parser."""

import itertools
import struct
from pathlib import Path
from typing import NamedTuple

BASE = 0xFF000000
TABLE = 0x68CA40
COUNT = 0x1200
ENTRY = struct.Struct("<HHIQ")
PATH = struct.Struct("<9I2f2I")
PAINT = struct.Struct("<II4fIII")
ARGC = {0: 0, 2: 2, 4: 2, 12: 6}  # close, move, line, cubic


class Stroke(NamedTuple):
    offset: int
    fields: tuple
    commands: bytes
    coord_offset: int
    coords: tuple


class Icon(NamedTuple):
    address: int
    width: int
    height: int
    kind: int
    bounds: tuple
    gradients: tuple
    paints: tuple
    paths: tuple
    end: int


def decode(data, code, *, table=TABLE):
    i = code - BASE
    if not 0 <= i < COUNT:
        raise ValueError(f"Invalid icon {code:#x}")
    w, h, kind, pos = ENTRY.unpack_from(data, table + ENTRY.size * i)
    if data[pos : pos + 4] != b"GVFF":
        raise ValueError(f"No FFVG header at {pos:#x}")
    size, npaths, npaints, nramp = struct.unpack_from("<4I", data, pos + 16)
    bounds = struct.unpack_from("<4f", data, pos + 40)
    if size != 56:
        raise ValueError(f"Unknown header size {size}")
    start = pos + size
    ramps = []
    for _ in range(nramp):
        (count,) = struct.unpack_from("<I", data, start)
        start += 4
        ramps.append(
            tuple(struct.unpack_from("<5f", data, start + 20 * k) for k in range(count))
        )
        start += 20 * count
    paints = tuple(
        PAINT.unpack_from(data, start + i * PAINT.size) for i in range(npaints)
    )
    start += PAINT.size * npaints
    paths = []
    for _ in range(npaths):
        fields = PATH.unpack_from(data, start)
        n, length = fields[-2:]
        cmd_start = start + PATH.size
        cmds = data[cmd_start : cmd_start + n]
        coord_start = cmd_start + ((n + 4) & ~3)  # full extra word if n already aligned
        if len(cmds) != n or sum(ARGC[x] for x in cmds) * 4 != length:
            raise ValueError(f"Malformed coordinate stream at {start:#x}")
        if max(fields[3:5]) >= npaints:
            raise ValueError(f"Invalid paint index at {start:#x}")
        coords = struct.unpack_from(f"<{length // 4}f", data, coord_start)
        paths.append(Stroke(start, fields, cmds, coord_start, coords))
        start = coord_start + length
    return Icon(pos, w, h, kind, bounds, tuple(ramps), paints, tuple(paths), start)


def verify_all(data):
    ends = {}
    npaths = ncommands = 0
    for code in range(BASE, BASE + COUNT):
        icon = decode(data, code)
        ends[icon.address] = icon.end
        npaths += len(icon.paths)
        ncommands += sum(len(p.commands) for p in icon.paths)
    starts = sorted(ends)
    for a, b in itertools.pairwise(starts):
        if (ends[a] + 7) & ~7 != b:
            raise ValueError(f"Unexpected gap after resource {a:#x}")
    if ends[starts[-1]] != 0xE4A728:
        raise ValueError("Unexpected last FFVG record length")
    return {
        "entries": COUNT,
        "unique": len(ends),
        "paths": npaths,
        "commands": ncommands,
    }


if __name__ == "__main__":
    import sys

    buf = (Path(__file__).resolve().parents[3] / "sd/stock-114/ffboot.bin").read_bytes()
    if len(sys.argv) == 1:
        print(verify_all(buf))
    for arg in sys.argv[1:]:
        ico = decode(buf, int(arg, 0))
        print(arg, f"{ico.address:#x}..{ico.end:#x}", ico.width, ico.height, ico.bounds)
        for path in ico.paths:
            print(
                f"  {path.offset:#x}",
                path.fields,
                path.commands.hex(),
                f"coords @ {path.coord_offset:#x}",
            )
