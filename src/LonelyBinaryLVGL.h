/*
  LonelyBinaryLVGL — LVGL on a Lonely Binary display, with nothing to configure.

      #include <LonelyBinaryDisplay.h>
      #include <LonelyBinaryLVGL.h>

      LB_Display display(LB_TFT_24);

      void setup() {
        display.begin(true);        // true = PSRAM framebuffer (recommended)
        LB_LVGL.begin(display);

        lv_obj_t *label = lv_label_create(lv_screen_active());
        lv_obj_add_style(label, &LB_Style::value, 0);
        lv_label_set_text(label, "24.6");
        lv_obj_center(label);
      }

      void loop() {
        LB_LVGL.loop();             // must be called often
      }

  WHAT THIS SAVES YOU:
    • lv_conf.h. LVGL normally makes you copy lv_conf_template.h into your
      libraries folder and rename it. A known-good one ships in this library
      and LVGL finds it on the include path. Nothing to copy, nothing to edit.
    • The flush callback, the draw buffers, the tick source and the refresh
      loop — all wired to the panel you already chose with LB_Display.
    • Touch. On a touch panel (LB_SQUARE_392_CTP, ...) the controller is
      registered as LVGL's pointer input, rotation included. Buttons, sliders
      and scrolling work with no input code in the sketch.
    • A flat, high-contrast style sheet (LB_Style) instead of LVGL's stock
      gradients and shadows.

  LVGL is vendored under src/lvgl (version in src/lvgl/VENDORED_VERSION),
  MIT-licensed, unmodified apart from removing platform back-ends and image
  decoders that cannot apply here, and the patches in tools/patches. See
  tools/vendor_lvgl.sh.

  MIT License · Lonely Binary
*/
#ifndef LONELY_BINARY_LVGL_H
#define LONELY_BINARY_LVGL_H

#include <Arduino.h>
#include <LonelyBinaryDisplay.h>
// Touch drivers register themselves when included (see LB_Touch.h). Every
// LVGL sketch gets them, so a touch panel just works; a sketch without LVGL
// that never includes them does not pay for Wire.
#include <LB_TouchGT911.h>
#include <LB_TouchXPT2046.h>

#include "lvgl/lvgl.h"
#include "LB_Styles.h"

// A 12 px bold pixel font with Chinese (all of GB2312), Latin and common
// symbols, 1 bpp: crisp on any panel, and a natural fit for setPixelScale().
// Only linked in when a sketch uses it. See THIRD_PARTY.md for its licence.
//     lv_obj_set_style_text_font(label, &lb_font_pixel_12, 0);
LV_FONT_DECLARE(lb_font_pixel_12);

// Anti-aliased sans fonts with Chinese (Noto Sans SC, all of GB2312), for
// colour panels. lb_font_sans_12 is Latin only (numbers, times). Each one is
// only linked in when a sketch uses it. See THIRD_PARTY.md for the licence.
LV_FONT_DECLARE(lb_font_sans_bold_16);
LV_FONT_DECLARE(lb_font_sans_14);
LV_FONT_DECLARE(lb_font_sans_12);

class LB_LVGL_Class {
 public:
  // Bring up LVGL against an already-begun LB_Display.
  //
  // Call display.begin(true) first if you can: with a canvas, LVGL renders
  // straight into the panel's framebuffer and the flush callback copies
  // nothing at all. Without one, LVGL falls back to a partial buffer of
  // `partialLines` rows, which still works but pushes every band over SPI.
  bool begin(LB_Display &display, uint16_t partialLines = 40);
  // The same, with the picture turned: `rotation` is 0, 90 or 270 (degrees clockwise). On an RGB panel (no MADCTL to
  // turn the picture) LVGL draws a portrait-sized frame of its own. A double-buffered panel gets every finished frame
  // turned into its other buffer before it is shown; a single-buffer (directScan) panel gets each changed rectangle turned
  // straight into the buffer it scans out. Touch points are turned back. lv_display_get_horizontal_resolution() is
  // then the panel's height. Boards that cannot do it ignore `rotation` and say so on Serial.
  bool begin(LB_Display &display, uint16_t partialLines, uint16_t rotation);
  // Big pixels: LVGL draws a frame `scale` times smaller than the panel and
  // every LVGL pixel is shown as a scale x scale block. For a retro or
  // pixel-art look (and a quarter of the drawing work at 2). Before begin();
  // 1 = off. Not combined with rotation. lv_display_get_horizontal_resolution()
  // is then the panel width / scale, and touch points are scaled down to match.
  //     LB_LVGL.setPixelScale(2);   // 240x240 panel -> 120x120 LVGL screen
  void setPixelScale(uint8_t scale) { _scale = scale ? scale : 1; }
  uint8_t pixelScale() const { return _scale; }

  // Called with every rectangle LVGL has drawn, in LVGL's own coordinates and
  // pixels (RGB565; `px` is the rectangle's top-left pixel and rows are
  // `stride` pixels apart), before it goes to the panel. For screenshots, a
  // remote view or tests: keep a copy, do not draw from here.
  typedef void (*FlushHook)(int32_t x, int32_t y, int32_t w, int32_t h,
                            const uint16_t *px, int32_t stride);
  void setFlushHook(FlushHook hook);

  /** The rotation in use: 0, 90 or 270. */
  uint16_t rotation() const;
  /** The panel buffer on show, when rotating (LVGL then draws into a frame of its own, so which of the panel's two buffers is
   *  shown is not LVGL's active buffer; on a single-buffer panel it is that buffer); nullptr when not rotating. */
  const uint16_t *shown() const;

  // Run LVGL's timers and redraw. Call this every time round loop(); it
  // returns quickly when there is nothing to do.
  void loop();

  lv_display_t *display() const { return _disp; }

  // LVGL's pointer input for the panel's touch controller, or nullptr when the
  // panel has none (or it did not answer — begin() on the display says which).
  lv_indev_t *touch() const { return _indev; }
  bool usingFramebuffer() const { return _direct; }

 private:
  lv_display_t *_disp = nullptr;
  lv_indev_t   *_indev = nullptr;
  void         *_buf  = nullptr;
  bool          _direct = false;
  uint8_t       _scale = 1;
};

extern LB_LVGL_Class LB_LVGL;

#endif  // LONELY_BINARY_LVGL_H
