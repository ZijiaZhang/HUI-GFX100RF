"""Print native camera icon IDs for the stock GFX100RF 1.14 UI."""

import struct
import sys
from pathlib import Path


def native_icons(data):
    """Follow the 1.14 UI debug enum comparisons and their string references."""
    mask = 0xFFFFFFFF
    reg = None
    key = None
    icons = {}
    for pc in range(0x1272D08, 0x1280434, 4):
        (word,) = struct.unpack_from("<I", data, pc)
        op = word & 0xFF80001F
        imm = (word >> 5) & 0xFFFF
        shift = (word >> 21 & 1) * 16
        if op == 0x12800001:
            reg = ~(imm << shift) & mask
        elif op == 0x52800001:
            reg = imm << shift
        elif op == 0x72800001:
            reg = (reg & ~(0xFFFF << shift)) | (imm << shift)
        elif word & 0xFFC003FF == 0x320003E1:
            # All ORR W1,WZR,#imm encodings in this enum use a 32-bit mask.
            n = 1 + (word >> 10 & 31)
            r = word >> 16 & 31
            bits = (1 << n) - 1
            reg = ((bits >> r) | (bits << (32 - r))) & mask
        elif word & 0xFFC003FF == 0x11000021:
            reg = (reg + (word >> 10 & 0xFFF)) & mask
        elif word == 0x6B01001F:
            key = reg
        elif word == 0x317FFC1F:
            key = (-0xFFF000) & mask
        elif op == 0x54000000 and key is not None:
            target = pc + 4 * ((word >> 5) & 0x7FFFF)
            if not 0x1280450 <= target <= 0x128DB54:
                raise ValueError(hex(target))
            page, add = struct.unpack_from("<II", data, target)
            if page & 0x9F00001F != 0x90000000 or add & 0xFFC003FF != 0x91000000:
                raise ValueError(hex(target))
            delta = ((page >> 5 & 0x7FFFF) << 2) | (page >> 29 & 3)
            addr = (target & ~4095) + (delta << 12) + (add >> 10 & 4095)
            icons[key] = data[addr : data.index(b"\0", addr, addr + 128)].decode(
                "ascii"
            )
            key = None
        else:
            raise ValueError(f"Unexpected 1.14 enum instruction at {pc:#x}")
    if len(icons) != 4588:
        raise ValueError("Incomplete UI enumeration")
    return icons


if __name__ == "__main__":
    for code, name in sorted(native_icons(Path(sys.argv[1]).read_bytes()).items()):
        print(f"{code:08x} {name}")
