#!/usr/bin/env python3
"""
Convert a BDF bitmap font to an LVGL 9 C font (1 bpp, pixel-exact).

    tools/bdf2lvgl.py FONT.bdf NAME OUT.c [--charset gb2312]

No Node.js / lv_font_conv needed, and nothing is re-rasterised: the bitmaps
in the BDF are copied bit for bit, so a pixel font stays a pixel font.

--charset picks the code points to keep:
  ascii    printable ASCII
  latin    ASCII + Latin-1
  gb2312   Latin + GB2312 (all 6763 Hanzi and its symbols) + general
           punctuation, arrows, shapes, CJK punctuation, full-width forms
  all      every glyph in the file
"""
import argparse, sys

EXTRA_RANGES = [(0x2000, 0x206F), (0x2190, 0x21FF), (0x2500, 0x25FF),
                (0x2600, 0x27BF), (0x3000, 0x303F), (0xFF00, 0xFFEF)]


def charset(name):
    s = set(range(0x20, 0x7F))
    if name == "ascii":
        return s
    s |= set(range(0xA0, 0x100))
    if name == "latin":
        return s
    if name == "gb2312":
        for hi in range(0xA1, 0xF8):
            for lo in range(0xA1, 0xFF):
                try:
                    s.add(ord(bytes([hi, lo]).decode("gb2312")))
                except UnicodeDecodeError:
                    pass
        for a, b in EXTRA_RANGES:
            s |= set(range(a, b + 1))
        return s
    if name == "all":
        return None
    raise SystemExit(f"unknown charset {name}")


def parse_bdf(path):
    glyphs, props = {}, {}
    g = None
    with open(path, encoding="latin-1") as f:
        lines = iter(f.read().splitlines())
    for line in lines:
        k, _, v = line.partition(" ")
        if k in ("FONT_ASCENT", "FONT_DESCENT"):
            props[k] = int(v)
        elif k == "STARTCHAR":
            g = {}
        elif k == "ENCODING" and g is not None:
            g["cp"] = int(v.split()[0])
        elif k == "DWIDTH" and g is not None:
            g["adv"] = int(v.split()[0])
        elif k == "BBX" and g is not None:
            g["w"], g["h"], g["x"], g["y"] = map(int, v.split())
        elif k == "BITMAP" and g is not None:
            rows = []
            for _ in range(g["h"]):
                rows.append(next(lines).strip())
            g["rows"] = rows
        elif k == "ENDCHAR" and g is not None:
            if g.get("cp", -1) >= 0:
                glyphs[g["cp"]] = g
            g = None
    return glyphs, props


def glyph_bits(g):
    """Row-major bits of the glyph box, MSB first."""
    bits = []
    for r in g["rows"]:
        val = int(r, 16) if r else 0
        nb = len(r) * 4
        for x in range(g["w"]):
            bits.append((val >> (nb - 1 - x)) & 1)
    return bits


def trim(g):
    """Drop empty rows/columns around the ink so the box is tight."""
    bits = glyph_bits(g)
    w, h = g["w"], g["h"]
    ink = [(x, y) for y in range(h) for x in range(w) if bits[y * w + x]]
    if not ink:
        return dict(g, w=0, h=0, bits=[])
    x0 = min(p[0] for p in ink); x1 = max(p[0] for p in ink)
    y0 = min(p[1] for p in ink); y1 = max(p[1] for p in ink)
    nb = [bits[y * w + x] for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)]
    # BDF y offset is the bottom of the box above the baseline; rows are top-down
    return dict(g, w=x1 - x0 + 1, h=y1 - y0 + 1, x=g["x"] + x0,
                y=g["y"] + (h - 1 - y1), bits=nb)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("bdf"); ap.add_argument("name"); ap.add_argument("out")
    ap.add_argument("--charset", default="gb2312")
    ap.add_argument("--source", default="", help="credit line for the header comment")
    a = ap.parse_args()

    glyphs, props = parse_bdf(a.bdf)
    want = charset(a.charset)
    cps = sorted(cp for cp in glyphs if (want is None or cp in want) and 0x20 <= cp <= 0xFFFF)
    ascent, descent = props.get("FONT_ASCENT", 0), props.get("FONT_DESCENT", 0)

    bitmap, dsc = [], []
    stream = []          # one continuous bit stream, as lv_font_conv writes it
    for cp in cps:
        g = trim(glyphs[cp])
        start = len(stream) // 8
        stream.extend(g["bits"])
        while len(stream) % 8:
            stream.append(0)     # each glyph starts on a byte
        dsc.append((start, g["adv"] * 16, g["w"], g["h"], g["x"], g["y"], cp))
    for i in range(0, len(stream), 8):
        b = 0
        for bit in stream[i:i + 8]:
            b = (b << 1) | bit
        bitmap.append(b)

    ascii_cps = [cp for cp in cps if cp < 0x7F]
    rest = [cp for cp in cps if cp >= 0x7F]
    ascii_contig = ascii_cps == list(range(0x20, 0x20 + len(ascii_cps)))
    if not ascii_contig:
        sys.exit("ASCII range has gaps; extend the converter")

    o = []
    o.append(f"/* {a.name}: {len(cps)} glyphs, 1 bpp, line height {ascent + descent} px.")
    o.append(f" * Converted bit for bit from {a.bdf.split('/')[-1]} by tools/bdf2lvgl.py.")
    if a.source:
        o.append(f" * {a.source}")
    o.append(" * Licensed under the SIL Open Font License 1.1, see THIRD_PARTY.md. */")
    o.append('#include "lvgl/lvgl.h"\n')
    o.append("static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {")
    for i in range(0, len(bitmap), 24):
        o.append("    " + ",".join(f"0x{b:02x}" for b in bitmap[i:i + 24]) + ",")
    o.append("};\n")
    o.append("static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {")
    o.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},")
    for (bi, adv, w, h, x, y, cp) in dsc:
        o.append(f"    {{.bitmap_index = {bi}, .adv_w = {adv}, .box_w = {w}, .box_h = {h}, .ofs_x = {x}, .ofs_y = {y}}}, /* U+{cp:04X} */")
    o.append("};\n")
    if rest:
        base = rest[0]
        o.append("static const uint16_t unicode_list_1[] = {")
        for i in range(0, len(rest), 16):
            o.append("    " + ",".join(f"0x{cp - base:x}" for cp in rest[i:i + 16]) + ",")
        o.append("};\n")
    o.append("static const lv_font_fmt_txt_cmap_t cmaps[] = {")
    o.append(f"    {{.range_start = 32, .range_length = {len(ascii_cps)}, .glyph_id_start = 1,"
             " .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0,"
             " .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY},")
    if rest:
        o.append(f"    {{.range_start = {rest[0]}, .range_length = {rest[-1] - rest[0] + 1},"
                 f" .glyph_id_start = {1 + len(ascii_cps)}, .unicode_list = unicode_list_1,"
                 f" .glyph_id_ofs_list = NULL, .list_length = {len(rest)},"
                 " .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY},")
    o.append("};\n")
    o.append("static const lv_font_fmt_txt_dsc_t font_dsc = {")
    o.append("    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc, .cmaps = cmaps,")
    o.append(f"    .kern_dsc = NULL, .kern_scale = 0, .cmap_num = {2 if rest else 1}, .bpp = 1,")
    o.append("    .kern_classes = 0, .bitmap_format = 0,")
    o.append("};\n")
    o.append(f"const lv_font_t {a.name} = {{")
    o.append("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,")
    o.append("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,")
    o.append(f"    .line_height = {ascent + descent},")
    o.append(f"    .base_line = {descent},")
    o.append("    .subpx = LV_FONT_SUBPX_NONE,")
    o.append("    .underline_position = -1, .underline_thickness = 1,")
    o.append("    .dsc = &font_dsc,")
    o.append("};")
    open(a.out, "w").write("\n".join(o) + "\n")
    print(f"{a.name}: {len(cps)} glyphs, {len(bitmap)} bitmap bytes -> {a.out}")


if __name__ == "__main__":
    main()
