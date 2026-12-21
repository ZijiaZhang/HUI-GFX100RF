"""Pack lossless per-symbol RLE for the LCD preview.

Each block starts with the little-endian RLE byte count, then a bit stream.
One canonical prefix codebook covers the 47 most-used literal bytes, an
escape with an eight-bit literal, and 16 match lengths. A match of 18 or
more bytes uses an extra byte for the length. One tag bit selects a
seven-bit distance for nearby matches, or ten bits for longer distances.
"""

import argparse
import re
from collections import Counter
from pathlib import Path

MASKS = "static const struct Mask { uint32_t start; uint16_t w, h; } masks[] = {"
PHRASES = "static const uint16_t phrases[] = {"
ENTRY = re.compile(r"\[(IMG_\w+)\] = \{ (\d+|0x[0-9a-f]+u), (\d+), (\d+) \},")
STREAM = "static const uint8_t coverage[] = {"
ESCAPE = 256
MATCH = ESCAPE + 1


def matches(raw, i):
    """Nearest encodable reference for each length, including overlap."""
    origin = max(0, i - 1024)
    for length in range(3, min(273, len(raw) - i) + 1):
        start = raw.rfind(raw[i : i + length], origin, i + length - 1)
        if start < 0:
            break
        yield length, i - start - 1


def tokens(raw):
    """Seed the prefix table using the longest available match."""
    i = 0
    while i < len(raw):
        token = (0, raw[i])
        for match in matches(raw, i):
            token = match
        yield token
        i += max(1, token[0])


def optimal_tokens(raw, book):
    """Minimize the remaining bit count at each byte for a fixed codebook."""
    cost = [0] * (len(raw) + 1)
    best = [None] * len(raw)
    for i in range(len(raw) - 1, -1, -1):
        value = raw[i]
        width = book[value][1] if value in book else book[ESCAPE][1] + 8
        cost[i] = width + cost[i + 1]
        best[i] = (0, value)
        for length, distance in matches(raw, i):
            symbol = MATCH + min(length, 18) - 3
            if symbol not in book:
                continue
            # Include the distance tag and the extra byte for long matches.
            bits = book[symbol][1] + (11 if distance >= 128 else 8)
            if length >= 18:
                bits += 8
            total = bits + cost[i + length]
            if total < cost[i]:
                cost[i] = total
                best[i] = (length, distance)
    i = 0
    while i < len(raw):
        yield best[i]
        i += max(1, best[i][0])


def codebook(blocks):
    # Count after matching. Frequently repeated bytes may already be covered
    # by references and never need a literal.
    freq = Counter(
        MATCH + min(n, 18) - 3 if n else value for block in blocks for n, value in block
    )
    literals = [k for k in freq if k < ESCAPE]
    for k in sorted(literals, key=freq.get, reverse=True)[47:]:
        freq[ESCAPE] += freq.pop(k)
    # Binary package-merge limits Huffman lengths to eight bits. This permits
    # a single lookup per token and bounds the whole decoder table to 512 B.
    leaves = sorted((count, [symbol]) for symbol, count in freq.items())
    if len(leaves) == 1:
        leaves.append((0, [ESCAPE]))
        leaves.sort()
    level = leaves
    for _ in range(7):
        pairs = [(a + b, x + y) for (a, x), (b, y) in zip(level[::2], level[1::2])]
        level = sorted(leaves + pairs)
    lengths = Counter(k for _, group in level[: 2 * len(leaves) - 2] for k in group)
    # Canonical prefixes, bit reversed because the stream is read LSB first.
    book, table = {}, [0] * 256
    slot = 0
    for width, symbol in sorted((n, k) for k, n in lengths.items()):
        prefix = int(f"{slot:08b}"[::-1], 2)
        book[symbol] = prefix, width
        for index in range(prefix, 256, 1 << width):
            table[index] = (width << 9) | symbol
        slot += 1 << (8 - width)
    if slot != 256 or not all(table):
        raise ValueError("Incomplete Huffman table")
    return book, table


def encode(size, block, book):
    if not 0 < size <= 65535:
        raise ValueError("Mask length outside uint16 range")
    bits = used = 0
    out = bytearray(size.to_bytes(2, "little"))

    def append(value, width):
        nonlocal bits, used
        bits |= value << used
        used += width
        while used >= 8:
            out.append(bits & 255)
            bits >>= 8
            used -= 8

    for length, value in block:
        if length:
            append(*book[MATCH + min(length, 18) - 3])
            if length >= 18:
                append(length - 18, 8)
            append(int(value >= 128), 1)
            append(value, 10 if value >= 128 else 7)
        elif value in book:
            append(*book[value])
        else:
            append(*book[ESCAPE])
            append(value, 8)
    if used:
        out.append(bits)
    return out


def decode(block, table):
    size = int.from_bytes(block[:2], "little")
    data = int.from_bytes(block[2:], "little")
    bit = 0

    def take(width):
        nonlocal bit
        start = bit
        bit += width
        return (data >> start) & ((1 << width) - 1)

    result = bytearray()
    while len(result) < size:
        entry = table[(data >> bit) & 255]
        bit += entry >> 9
        symbol = entry & 511
        if symbol <= ESCAPE:
            result.append(symbol if symbol < ESCAPE else take(8))
        else:
            length = symbol - MATCH + 3
            if length == 18:
                length += take(8)
            offset = take(10 if take(1) else 7) + 1
            for _ in range(length):
                result.append(result[-offset])
    if (bit + 7) // 8 + 2 != len(block):
        raise ValueError("Mask block length mismatch")
    return result


def read_masks(header):
    prefix, body = header.split(MASKS)
    entries = []
    for line in body.strip().removesuffix("};").splitlines():
        match = ENTRY.fullmatch(line.strip())
        if not match:
            raise ValueError(f"Malformed mask entry: {line}")
        name, offset, width, height = match.groups()
        start = int(offset.removesuffix("u"), 0)
        w, h = int(width), int(height)
        if not 0 < w < 1024 or h > 65535 or (h == 0) != offset.endswith("u"):
            raise ValueError(f"Invalid dimensions or offset type for {name}")
        entries.append((name, start, w, h))
    if [e[0] for e in entries] != re.findall(r"\b(IMG_\w+),", prefix):
        raise ValueError("Missing or out-of-order mask entry")
    return prefix, entries


def pixel_count(raw):
    runs = iter(raw)
    total = 0
    for value in runs:
        length = (value & 15) + 1
        if length == 16:
            extra = next(runs, None)
            if extra is None:
                raise ValueError("Truncated RLE length")
            length += extra
        total += length
    return total


def pack_phrases(codes, width=10):
    """Pack little-endian glyph numbers, with zero terminating each phrase."""
    if not codes or codes[-1]:
        raise ValueError("Missing phrase terminator")
    mask = (1 << width) - 1
    if any(not 0 <= code <= mask for code in codes):
        raise ValueError(f"Phrase glyph outside the {width}-bit range")
    packed = bytearray()
    for start in range(0, len(codes), 8):
        group = codes[start : start + 8]
        word = sum(code << (width * i) for i, code in enumerate(group))
        packed.extend(word.to_bytes((len(group) * width + 7) // 8, "little"))
    # Check every offset, including terminators and the partial last group.
    for i, code in enumerate(codes):
        pos, shift = divmod(width * i, 8)
        window = int.from_bytes(packed[pos : pos + 3], "little")
        if (window >> shift) & mask != code:
            raise ValueError(f"Incorrect phrase round trip at index {i}")
    return packed


def compact_header(prefix, entries, offsets, masks):
    # Image offsets count aligned words. A zero height marks a
    # phrase, whose start still counts codes in the glyph list.
    heights = sorted({0, *(h for _, _, _, h in entries)})
    if len(heights) > 64:
        raise ValueError("More than 64 distinct mask heights")
    phrases = []
    if "#define HAS_PHRASES" in prefix:
        before, body = prefix.split(PHRASES)
        data, after = body.split("};", 1)
        phrases = [int(x) for x in data.split(",") if x.strip()]
        packed = pack_phrases(phrases, 11)
        packed.append(0)  # Allow a 3-byte read at the last code.
        rows = [
            "    " + ",".join(map(str, packed[i : i + 24])) + ","
            for i in range(0, len(packed), 24)
        ]
        prefix = (
            before
            + f"#define PHRASE_11_COUNT {len(phrases)}\n"
            + "static const uint8_t phrases[] = {\n"
            + "\n".join(rows)
            + "\n};"
            + after
        )
        first = next(i for i, e in enumerate(entries) if e[0] == "IMG_D_LETTER_0")
    rows = [
        "static const uint16_t mask_heights[] = {" + ",".join(map(str, heights)) + "};",
        "static const struct Mask { uint16_t start; uint16_t w:10, height_index:6; } masks[] = {",
    ]
    for name, start, w, h in entries:
        if h:
            if pixel_count(masks[start]) != w * h:
                raise ValueError(f"Incorrect RLE dimensions for {name}")
            start = offsets[start] // 4
        else:
            if (
                start >= len(phrases)
                or not phrases[start]
                or (start and phrases[start - 1])
            ):
                raise ValueError(f"Invalid phrase start for {name}")
            width = 8
            for code in phrases[start : phrases.index(0, start)]:
                index = first + code - 1
                if not 0 < code or index >= len(entries) or not entries[index][3]:
                    raise ValueError(f"Invalid glyph in {name}")
                width += entries[index][2] - 8
            if width != w:
                raise ValueError(f"Incorrect phrase width for {name}")
        if not 0 <= start <= 65535:
            raise ValueError(f"Offset outside uint16 range for {name}")
        rows.append(f"    [{name}] = {{ {start}, {w}, {heights.index(h)} }},")
    return prefix + "\n".join(rows) + "\n};\n"


def render(source):
    header, body = source.split(STREAM)
    prefix, entries = read_masks(header)
    payload, footer = body.split("};", 1)
    stream = bytes(int(x) for x in payload.split(",") if x.strip())
    starts = sorted({a for _, a, _, h in entries if h})
    if not starts or starts[0] != 0 or starts[-1] >= len(stream):
        raise ValueError("Unexpected mask table")
    masks = {a: stream[a:b] for a, b in zip(starts, starts[1:] + [len(stream)])}
    # Recount the selected tokens once. Only the final table goes on the camera.
    seed, _ = codebook(tokens(raw) for raw in masks.values())
    blocks = {a: list(optimal_tokens(raw, seed)) for a, raw in masks.items()}
    book, table = codebook(blocks.values())
    packed = bytearray()
    offsets = {}
    seen = {}
    max_length = 0
    for begin, raw in masks.items():
        if raw in seen:
            offsets[begin] = seen[raw]
            continue
        block = encode(len(raw), blocks[begin], book)
        if decode(block, table) != raw:
            raise ValueError(f"Incorrect RLE round trip at offset {begin}")
        while len(packed) & 3:
            packed.append(0)
        offsets[begin] = seen[raw] = len(packed)
        packed.extend(block)
        max_length = max(max_length, len(raw))
    if len(packed) > 4 * 65536:
        raise ValueError("Mask stream exceeds the 16-bit word address space")
    # Keep complete symbols together. Each bank has its own three guard
    # bytes for the decoder. Only the tail lives in the second bank.
    split = min(pos for pos in offsets.values() if len(packed) - pos + 3 <= 0x18000)
    header = compact_header(prefix, entries, offsets, masks)
    def bank(name, data):
        data.extend(b"\0\0\0")
        rows = [
            "    " + ",".join(map(str, data[i : i + 24])) + ","
            for i in range(0, len(data), 24)
        ]
        return name + "\n" + "\n".join(rows) + "\n};\n"
    size = len(packed) + 2 * len(table)
    print(
        f"{len(seen)} distinct masks: {len(stream)} -> {size} bytes, "
        f"{len(stream) - size} saved, {max_length} bytes workspace"
    )
    codes = ",".join(map(str, table))
    return (
        header
        + f"#define MASK_WORKSPACE {max_length}\n"
        + f"static const uint16_t mask_codes[] = {{{codes}}};\n"
        + f"#define COVERAGE_SPLIT {split}u\n"
        + bank(STREAM, packed[:split])
        + bank('static const uint8_t font_tail[] __attribute__((section(".catalog"))) = {', packed[split:])
        + footer
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.output.resolve() == args.source.resolve():
        parser.error("Write to a separate preview include directory")
    result = render(args.source.read_text(encoding="ascii"))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(result, encoding="ascii", newline="\n")


if __name__ == "__main__":
    main()
