// Render a TTF/OTF font into an LVGL 9 C font, anti-aliased, on a Mac.
//
//     swift tools/ttf2lvgl.swift FONT.otf SIZE NAME OUT.c [--bpp 4] [--charset gb2312|latin|ascii] [--source "credit"]
//
// Uses macOS CoreText to rasterise, so no Node.js / lv_font_conv / FreeType
// is needed. --charset gb2312 keeps Latin-1, all of GB2312 (6763 Hanzi plus
// its symbols, kana and Greek/Cyrillic) and common punctuation, arrows and
// shapes — enough for a Chinese UI in a few hundred KB.
import Foundation
import CoreText
import CoreGraphics

var args = Array(CommandLine.arguments.dropFirst())
func opt(_ k: String, _ d: String) -> String {
  if let i = args.firstIndex(of: k), i + 1 < args.count { let v = args[i + 1]; args.removeSubrange(i...i + 1); return v }
  return d
}
let bpp = Int(opt("--bpp", "4"))!
let charsetName = opt("--charset", "gb2312")
let source = opt("--source", "")
guard args.count == 4, let size = Double(args[1]) else {
  print("usage: ttf2lvgl.swift FONT SIZE NAME OUT.c [--bpp 4] [--charset gb2312|latin|ascii] [--source text]"); exit(1)
}
let fontPath = args[0], name = args[2], outPath = args[3]

// ---- Character set ------------------------------------------------------------
var cps = Set<UInt32>(0x20...0x7E)
if charsetName != "ascii" { cps.formUnion(0xA0...0xFF) }
if charsetName == "gb2312" {
  let gb = CFStringConvertEncodingToNSStringEncoding(CFStringEncoding(CFStringEncodings.GB_18030_2000.rawValue))
  for hi in 0xA1...0xF7 { for lo in 0xA1...0xFE {
    if let s = String(data: Data([UInt8(hi), UInt8(lo)]), encoding: String.Encoding(rawValue: gb)),
       let u = s.unicodeScalars.first, s.unicodeScalars.count == 1 { cps.insert(u.value) }
  } }
  for (a, b) in [(0x2000, 0x206F), (0x2190, 0x21FF), (0x2500, 0x27BF), (0x3000, 0x303F), (0xFF00, 0xFFEF)] {
    cps.formUnion(UInt32(a)...UInt32(b))
  }
}

// ---- Font ---------------------------------------------------------------------------
guard let descs = CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath: fontPath) as CFURL) as? [CTFontDescriptor],
      let desc = descs.first else { print("cannot open \(fontPath)"); exit(1) }
let font = CTFontCreateWithFontDescriptor(desc, CGFloat(size), nil)
let ascent = CTFontGetAscent(font), descent = CTFontGetDescent(font)
let lineHeight = Int(ceil(ascent + descent)), baseLine = Int(ceil(descent))

struct G { var cp: UInt32; var adv: Int; var w: Int; var h: Int; var x: Int; var y: Int; var px: [UInt8] }
var glyphs: [G] = []
let maxv = (1 << bpp) - 1

for cp in cps.sorted() {
  guard let scalar = Unicode.Scalar(cp) else { continue }
  var chars = Array(String(Character(scalar)).utf16)
  var glyph = CGGlyph(0)
  if !CTFontGetGlyphsForCharacters(font, &chars, &glyph, 1) || (glyph == 0 && cp != 0x20) { continue }
  var adv = CGSize.zero
  CTFontGetAdvancesForGlyphs(font, .horizontal, &glyph, &adv, 1)
  var rect = CGRect.zero
  CTFontGetBoundingRectsForGlyphs(font, .horizontal, &glyph, &rect, 1)
  let x0 = Int(floor(rect.minX)) - 1, y0 = Int(floor(rect.minY)) - 1
  let w = Int(ceil(rect.maxX)) + 1 - x0, h = Int(ceil(rect.maxY)) + 1 - y0
  var g = G(cp: cp, adv: Int((adv.width * 16).rounded()), w: 0, h: 0, x: 0, y: 0, px: [])
  if rect.isEmpty || w <= 0 || h <= 0 { glyphs.append(g); continue }

  var buf = [UInt8](repeating: 0, count: w * h)
  let ctx = CGContext(data: &buf, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w,
                      space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.none.rawValue)!
  ctx.setAllowsAntialiasing(true); ctx.setShouldAntialias(true)
  ctx.setAllowsFontSmoothing(false); ctx.setShouldSmoothFonts(false)
  ctx.setFillColor(gray: 1, alpha: 1)
  var pos = CGPoint(x: -CGFloat(x0), y: -CGFloat(y0))
  CTFontDrawGlyphs(font, &glyph, &pos, 1, ctx)
  // Memory row 0 is the top of the image. Trim empty edges.
  func v(_ c: Int, _ r: Int) -> Int { Int(buf[r * w + c]) * maxv / 255 }
  var top = 0, bottom = h - 1, left = 0, right = w - 1
  while top <= bottom && (0..<w).allSatisfy({ v($0, top) == 0 }) { top += 1 }
  while bottom >= top && (0..<w).allSatisfy({ v($0, bottom) == 0 }) { bottom -= 1 }
  if top > bottom { glyphs.append(g); continue }
  while (top...bottom).allSatisfy({ v(left, $0) == 0 }) { left += 1 }
  while (top...bottom).allSatisfy({ v(right, $0) == 0 }) { right -= 1 }
  g.w = right - left + 1; g.h = bottom - top + 1
  g.x = x0 + left
  g.y = y0 + (h - 1 - bottom)                    // bottom of the box above the baseline
  for r in top...bottom { for c in left...right { g.px.append(UInt8(v(c, r))) } }
  glyphs.append(g)
}

// ---- Pack and write ----------------------------------------------------------------------
var bitmap: [UInt8] = []
var index: [Int] = []
for g in glyphs {
  index.append(bitmap.count)
  var acc = 0, n = 0
  for p in g.px { acc = (acc << bpp) | Int(p); n += bpp; if n == 8 { bitmap.append(UInt8(acc)); acc = 0; n = 0 } }
  if n > 0 { bitmap.append(UInt8(acc << (8 - n))) }
}
let ascii = glyphs.filter { $0.cp < 0x7F }
let rest = glyphs.filter { $0.cp >= 0x7F }
var o = "/* \(name): \(glyphs.count) glyphs, \(bpp) bpp, \(Int(size)) px, line height \(lineHeight) px.\n"
o += " * Rendered from \((fontPath as NSString).lastPathComponent) by tools/ttf2lvgl.swift.\n"
if !source.isEmpty { o += " * \(source)\n" }
o += " * Licensed under the SIL Open Font License 1.1, see THIRD_PARTY.md. */\n#include \"lvgl/lvgl.h\"\n\n"
o += "static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {\n"
for i in stride(from: 0, to: bitmap.count, by: 24) {
  o += "    " + bitmap[i..<min(i + 24, bitmap.count)].map { String(format: "0x%02x", $0) }.joined(separator: ",") + ",\n"
}
o += "};\n\nstatic const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {\n"
o += "    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},\n"
for (i, g) in glyphs.enumerated() {
  o += "    {.bitmap_index = \(index[i]), .adv_w = \(g.adv), .box_w = \(g.w), .box_h = \(g.h), .ofs_x = \(g.x), .ofs_y = \(g.y)},\n"
}
o += "};\n\n"
if let base = rest.first?.cp {
  o += "static const uint16_t unicode_list_1[] = {\n"
  for i in stride(from: 0, to: rest.count, by: 16) {
    o += "    " + rest[i..<min(i + 16, rest.count)].map { String(format: "0x%x", $0.cp - base) }.joined(separator: ",") + ",\n"
  }
  o += "};\n\n"
}
o += "static const lv_font_fmt_txt_cmap_t cmaps[] = {\n"
o += "    {.range_start = 32, .range_length = \(ascii.count), .glyph_id_start = 1, .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY},\n"
if let base = rest.first?.cp, let last = rest.last?.cp {
  o += "    {.range_start = \(base), .range_length = \(last - base + 1), .glyph_id_start = \(1 + ascii.count), .unicode_list = unicode_list_1, .glyph_id_ofs_list = NULL, .list_length = \(rest.count), .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY},\n"
}
o += "};\n\nstatic const lv_font_fmt_txt_dsc_t font_dsc = {\n"
o += "    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc, .cmaps = cmaps,\n"
o += "    .kern_dsc = NULL, .kern_scale = 0, .cmap_num = \(rest.isEmpty ? 1 : 2), .bpp = \(bpp),\n"
o += "    .kern_classes = 0, .bitmap_format = 0,\n};\n\n"
o += "const lv_font_t \(name) = {\n    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,\n    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,\n"
o += "    .line_height = \(lineHeight),\n    .base_line = \(baseLine),\n    .subpx = LV_FONT_SUBPX_NONE,\n"
o += "    .underline_position = -2, .underline_thickness = 1,\n    .dsc = &font_dsc,\n};\n"
try! o.write(toFile: outPath, atomically: true, encoding: .utf8)
print("\(name): \(glyphs.count) glyphs, \(bitmap.count) bitmap bytes -> \(outPath)")
