/*
  00_Hello — a live LVGL gauge and readout on a Lonely Binary screen.

  The first of a series that goes from here to a full settings app, one idea
  per example. Start at 00 and go in order; each one assumes the ones before.

  YOU WILL LEARN
    - the four lines every LVGL sketch here starts with
    - that LVGL owns the screen: you create objects, it draws them
    - that loop() must call LB_LVGL.loop() often, or nothing moves

  Nothing to configure. No lv_conf.h to copy, no flush callback to write.

  TO USE A DIFFERENT SCREEN, CHANGE ONE LINE — the LB_* constant below:
      LB_TFT_096  LB_TFT_18  LB_TFT_20  LB_TFT_24  LB_TFT_28  LB_TFT_35
      LB_NARROW_114  LB_NARROW_168  LB_NARROW_19  LB_NARROW_225  LB_NARROW_279
      LB_SQUARE_392_CTP  (touch)

  Tools > Board: "ESP32S3 Dev Module" or "ESP32 Dev Module".
  On a board with PSRAM, also set Tools > PSRAM to Enabled — display.begin(true)
  then renders with no copy at all.
*/
#include <LonelyBinaryDisplay.h>
#include <LonelyBinaryLVGL.h>

// ---- GPIO wiring. Every pin this sketch uses is here - change the numbers to match
// ---- your board; nothing below refers to a GPIO by number. -1 = not connected.
#if CONFIG_IDF_TARGET_ESP32S3   // ESP32-S3 (Lonely Binary kit)
  #define PIN_CS    10
  #define PIN_RST   42
  #define PIN_DC     2
  #define PIN_MOSI  11
  #define PIN_SCLK  12
  #define PIN_MISO  -1   // not used by the display
  #define PIN_BL    41   // backlight (PWM)
#else                           // classic ESP32
  #define PIN_CS    15
  #define PIN_RST    4
  #define PIN_DC     2
  #define PIN_MOSI  23
  #define PIN_SCLK  18
  #define PIN_MISO  -1   // not used by the display
  #define PIN_BL    32   // backlight (PWM)
#endif

// only for LB_SQUARE_392_CTP (8-bit parallel); the SPI screens use the pins above
#if CONFIG_IDF_TARGET_ESP32S3   // ESP32-S3 (Lonely Binary kit)
  #define PIN_PAR_D0          4   // 8-bit data bus
  #define PIN_PAR_D1          5
  #define PIN_PAR_D2          6
  #define PIN_PAR_D3          7
  #define PIN_PAR_D4         15
  #define PIN_PAR_D5         16
  #define PIN_PAR_D6         17
  #define PIN_PAR_D7         18
  #define PIN_PAR_WR          8   // write strobe
  #define PIN_PAR_DC          9
  #define PIN_PAR_RST        42
  #define PIN_PAR_BL         41   // backlight (PWM)
  #define PIN_PAR_CS         -1   // tied low on the breakout
  #define PIN_PAR_RD         -1   // tied high on the breakout
  #define PIN_PAR_TOUCH_SDA   1   // I2C touch
  #define PIN_PAR_TOUCH_SCL   2
  #define PIN_PAR_TOUCH_INT  40
  #define PIN_PAR_TOUCH_RST  39
#else                           // classic ESP32
  #define PIN_PAR_D0          5   // 8-bit data bus
  #define PIN_PAR_D1         17
  #define PIN_PAR_D2         16
  #define PIN_PAR_D3         15
  #define PIN_PAR_D4         13
  #define PIN_PAR_D5         26
  #define PIN_PAR_D6         14
  #define PIN_PAR_D7         27
  #define PIN_PAR_WR          4   // write strobe
  #define PIN_PAR_DC         23
  #define PIN_PAR_RST        33
  #define PIN_PAR_BL         32   // backlight (PWM)
  #define PIN_PAR_CS         -1   // tied low on the breakout
  #define PIN_PAR_RD         -1   // tied high on the breakout
  #define PIN_PAR_TOUCH_SDA  21   // I2C touch
  #define PIN_PAR_TOUCH_SCL  22
  #define PIN_PAR_TOUCH_INT  18
  #define PIN_PAR_TOUCH_RST  19
#endif

LB_Display display(LB_TFT_24);

static lv_obj_t *arc;
static lv_obj_t *reading;

void setup() {
  Serial.begin(115200);
  delay(300);

  LB_Wiring pins = LB_WIRING;   // keeps the SPI bus that fits this chip
  pins.cs = PIN_CS;  pins.rst = PIN_RST;  pins.dc = PIN_DC;
  pins.mosi = PIN_MOSI;  pins.sclk = PIN_SCLK;  pins.miso = PIN_MISO;
  pins.backlight = PIN_BL;
  display.setWiring(pins);

  LB_WiringPar8 pinsPar8 = LB_WIRING_PAR8;
  const int8_t dataPins[8] = {PIN_PAR_D0, PIN_PAR_D1, PIN_PAR_D2, PIN_PAR_D3, PIN_PAR_D4, PIN_PAR_D5, PIN_PAR_D6, PIN_PAR_D7};
  for (int i = 0; i < 8; i++) pinsPar8.data[i] = dataPins[i];
  pinsPar8.wr = PIN_PAR_WR;  pinsPar8.dc = PIN_PAR_DC;  pinsPar8.rst = PIN_PAR_RST;  pinsPar8.backlight = PIN_PAR_BL;
  pinsPar8.cs = PIN_PAR_CS;  pinsPar8.rd = PIN_PAR_RD;
  pinsPar8.touchSda = PIN_PAR_TOUCH_SDA;  pinsPar8.touchScl = PIN_PAR_TOUCH_SCL;
  pinsPar8.touchInt = PIN_PAR_TOUCH_INT;  pinsPar8.touchRst = PIN_PAR_TOUCH_RST;
  display.setWiring(pinsPar8);

  // true asks for a framebuffer. Without the room for one (no PSRAM) it says
  // so and carries on without, and LVGL renders in bands instead - so it is
  // always safe to ask.
  display.begin(true);
  if (!LB_LVGL.begin(display)) {
    Serial.println("LVGL failed to start");
    return;
  }

  display.printInfo();
  Serial.printf("LVGL zero-copy framebuffer: %s\n",
                LB_LVGL.usingFramebuffer() ? "yes" : "no");

  lv_obj_t *scr = lv_screen_active();

  // Caption
  lv_obj_t *cap = lv_label_create(scr);
  lv_obj_add_style(cap, &LB_Style::label, 0);
  lv_label_set_text(cap, "TEMPERATURE");
  lv_obj_align(cap, LV_ALIGN_TOP_MID, 0, 8);

  // The gauge. lv_arc is anti-aliased because lv_conf.h turns on
  // LV_DRAW_SW_COMPLEX — that is the difference between this and a staircase.
  arc = lv_arc_create(scr);
  int16_t d = LV_MIN(display.width(), display.height()) - 40;
  lv_obj_set_size(arc, d, d);
  lv_arc_set_rotation(arc, 135);
  lv_arc_set_bg_angles(arc, 0, 270);
  lv_arc_set_range(arc, 0, 100);
  lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
  lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_color(arc, LB_Style::accent, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc, LB_Style::muted, LV_PART_MAIN);
  lv_obj_center(arc);

  // The number, sized to the panel.
  reading = lv_label_create(scr);
  lv_obj_add_style(reading, &LB_Style::value, 0);
  lv_obj_set_style_text_font(reading, LB_Style::valueFontFor(d), 0);
  lv_label_set_text(reading, "--");
  lv_obj_center(reading);
}

void loop() {
  static uint32_t last = 0;
  static int v = 0;
  static int dir = 1;

  if (millis() - last > 60) {
    last = millis();
    v += dir;
    if (v >= 100 || v <= 0) dir = -dir;

    lv_arc_set_value(arc, v);
    lv_label_set_text_fmt(reading, "%d", v);

    // Same three-state colour mapping everything else uses.
    LB_Style::setLevel(reading, v > 85   ? LB_Style::LEVEL_CRIT
                              : v > 70   ? LB_Style::LEVEL_WARN
                                         : LB_Style::LEVEL_OK);
  }

  LB_LVGL.loop();     // must be called often
}
