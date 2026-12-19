# Third-party code

## LVGL — `src/lvgl/`

LVGL v9.5.0, vendored. MIT licensed. Sources this library cannot use (desktop
back-ends, most image decoders, ARM Helium assembly) are removed, and one change
is made to the code:

- [`tools/patches/cjk-line-break.patch`](tools/patches/cjk-line-break.patch)
  modifies `src/misc/lv_text.c` and `src/misc/lv_text_private.h` so that closing
  CJK punctuation never starts a line and opening CJK punctuation never ends one.

Everything else is as released. LVGL's own licence text ships alongside it at
[`src/lvgl/LICENCE.txt`](src/lvgl/LICENCE.txt); the vendored version is recorded
in `src/lvgl/VENDORED_VERSION` and re-vendoring is done with
[`tools/vendor_lvgl.sh`](tools/vendor_lvgl.sh), which applies the patch.

MIT imposes no obligation beyond retaining that notice, so LVGL can be shipped
inside a closed product without further conditions.

## Pixel font — `src/LB_FontPixel12.c` (`lb_font_pixel_12`)

A 12 px bold pixel font with Latin, all 6763 GB2312 Hanzi and common symbols
(8193 glyphs, about 130 KB of bitmaps, linked only if a sketch uses it).
Converted bit for bit with [`tools/bdf2lvgl.py`](tools/bdf2lvgl.py) from
**Fusion Bold Pixel Font** 12 px proportional zh_Hans v2026.11.10,
Copyright (c) 2026 TakWolf, <https://github.com/pixel-font-studio/fusion-bold-pixel-font>.

Licensed under the SIL Open Font License 1.1; the full text ships at
[`src/fonts_licences/OFL-FusionBoldPixel.txt`](src/fonts_licences/OFL-FusionBoldPixel.txt).
OFL allows embedding in a closed product, commercial or not; keep that licence
file with what you ship and do not sell the font on its own.

## Sans fonts — `src/LB_FontSansBold16.c`, `src/LB_FontSans14.c`, `src/LB_FontSans12.c`

Anti-aliased (4 bpp) sans fonts with Chinese: `lb_font_sans_bold_16` and
`lb_font_sans_14` cover Latin-1, all of GB2312 and common symbols (about 8000
glyphs, 940 KB and 690 KB of bitmaps); `lb_font_sans_12` is Latin only. Each is
linked only if a sketch uses it. Rendered with
[`tools/ttf2lvgl.swift`](tools/ttf2lvgl.swift) from **Noto Sans SC** (Noto Sans
CJK, derived from Source Han Sans), Copyright 2014-2021 Adobe,
<https://github.com/notofonts/noto-cjk>.

Licensed under the SIL Open Font License 1.1; the full text ships at
[`src/fonts_licences/OFL-NotoSansCJK.txt`](src/fonts_licences/OFL-NotoSansCJK.txt).

## Why vendored rather than depended on

LVGL normally makes you copy `lv_conf_template.h` into your libraries folder,
rename it, and flip `#if 0` to `#if 1` before anything compiles — the same trap
as `TFT_eSPI`'s `User_Setup.h`, and where most people give up. Vendoring lets a
known-good `lv_conf.h` ship inside `src/`, where Arduino puts it on the include
path automatically, so there is nothing to configure.
