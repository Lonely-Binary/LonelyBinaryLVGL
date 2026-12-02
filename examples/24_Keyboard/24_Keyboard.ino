/*
  24_Keyboard — type text on the screen.

  YOU WILL LEARN
    - lv_textarea: one line, placeholder text, password dots, max length
    - lv_keyboard: an on-screen keyboard that types into a textarea
    - moving the keyboard between fields when a field is tapped (FOCUSED)
    - READY (the tick key) and CANCEL (the keyboard key) events
    - a number-only keyboard for a PIN

  TOUCH: required. Use a touch panel such as LB_SQUARE_392_CTP. The keyboard
  needs width: 240 pixels is a squeeze, 320 is comfortable.
*/
#include <LonelyBinaryDisplay.h>
#include <LonelyBinaryLVGL.h>

// ---- GPIO wiring. Every pin this sketch uses is here - change the numbers to match
// ---- your board; nothing below refers to a GPIO by number. -1 = not connected.
#if CONFIG_IDF_TARGET_ESP32S3   // ESP32-S3 (Lonely Binary kit)
  #define PIN_D0          4   // 8-bit data bus
  #define PIN_D1          5
  #define PIN_D2          6
  #define PIN_D3          7
  #define PIN_D4         15
  #define PIN_D5         16
  #define PIN_D6         17
  #define PIN_D7         18
  #define PIN_WR          8   // write strobe
  #define PIN_DC          9
  #define PIN_RST        42
  #define PIN_BL         41   // backlight (PWM)
  #define PIN_CS         -1   // tied low on the breakout
  #define PIN_RD         -1   // tied high on the breakout
  #define PIN_TOUCH_SDA   1   // I2C touch
  #define PIN_TOUCH_SCL   2
  #define PIN_TOUCH_INT  40
  #define PIN_TOUCH_RST  39
#else                           // classic ESP32
  #define PIN_D0          5   // 8-bit data bus
  #define PIN_D1         17
  #define PIN_D2         16
  #define PIN_D3         15
  #define PIN_D4         13
  #define PIN_D5         26
  #define PIN_D6         14
  #define PIN_D7         27
  #define PIN_WR          4   // write strobe
  #define PIN_DC         23
  #define PIN_RST        33
  #define PIN_BL         32   // backlight (PWM)
  #define PIN_CS         -1   // tied low on the breakout
  #define PIN_RD         -1   // tied high on the breakout
  #define PIN_TOUCH_SDA  21   // I2C touch
  #define PIN_TOUCH_SCL  22
  #define PIN_TOUCH_INT  18
  #define PIN_TOUCH_RST  19
#endif

LB_Display display(LB_SQUARE_392_CTP);

static lv_obj_t *kb, *name, *pass, *pin, *hello;

// A field was tapped: point the keyboard at it, in the right mode.
static void onFocus(lv_event_t *e) {
  lv_obj_t *ta = (lv_obj_t *)lv_event_get_target(e);
  lv_keyboard_set_textarea(kb, ta);
  lv_keyboard_set_mode(kb, ta == pin ? LV_KEYBOARD_MODE_NUMBER : LV_KEYBOARD_MODE_TEXT_LOWER);
  lv_obj_remove_flag(kb, LV_OBJ_FLAG_HIDDEN);
}

// The tick key (READY) or the hide-keyboard key (CANCEL).
static void onKeyboard(lv_event_t *e) {
  lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);
  if (lv_event_get_code(e) == LV_EVENT_READY) {
    const char *n = lv_textarea_get_text(name);
    lv_label_set_text_fmt(hello, "Hello, %s!  (password %d chars, PIN %s)", n[0] ? n : "stranger",
                          (int)strlen(lv_textarea_get_text(pass)), lv_textarea_get_text(pin));
  }
  // Nothing is being typed into now: drop the cursor.
  lv_obj_remove_state(lv_keyboard_get_textarea(kb), LV_STATE_FOCUSED);
}

static lv_obj_t *field(lv_obj_t *parent, const char *placeholder) {
  lv_obj_t *ta = lv_textarea_create(parent);
  lv_textarea_set_one_line(ta, true);
  lv_textarea_set_placeholder_text(ta, placeholder);
  lv_obj_set_width(ta, lv_pct(100));
  lv_obj_add_event_cb(ta, onFocus, LV_EVENT_FOCUSED, nullptr);
  return ta;
}

void setup() {
  Serial.begin(115200);
  LB_WiringPar8 pins = LB_WIRING_PAR8;
  const int8_t dataPins[8] = {PIN_D0, PIN_D1, PIN_D2, PIN_D3, PIN_D4, PIN_D5, PIN_D6, PIN_D7};
  for (int i = 0; i < 8; i++) pins.data[i] = dataPins[i];
  pins.wr = PIN_WR;  pins.dc = PIN_DC;  pins.rst = PIN_RST;  pins.backlight = PIN_BL;
  pins.cs = PIN_CS;  pins.rd = PIN_RD;
  pins.touchSda = PIN_TOUCH_SDA;  pins.touchScl = PIN_TOUCH_SCL;
  pins.touchInt = PIN_TOUCH_INT;  pins.touchRst = PIN_TOUCH_RST;
  display.setWiring(pins);

  display.begin(true);
  LB_LVGL.begin(display);
  if (!LB_LVGL.touch()) Serial.println("This example needs a touch panel, e.g. LB_SQUARE_392_CTP.");

  lv_obj_t *scr = lv_screen_active();
  const int32_t h = display.height();

  // The form takes the top; the keyboard slides over the bottom half.
  lv_obj_t *form = lv_obj_create(scr);
  lv_obj_remove_style_all(form);
  lv_obj_set_size(form, lv_pct(100), h / 2);
  lv_obj_set_flex_flow(form, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_all(form, 8, 0);
  lv_obj_set_style_pad_row(form, 6, 0);

  name = field(form, "Your name");
  pass = field(form, "Password");
  lv_textarea_set_password_mode(pass, true);    // dots; the last key shows briefly
  pin = field(form, "4-digit PIN");
  lv_textarea_set_max_length(pin, 4);
  lv_textarea_set_accepted_chars(pin, "0123456789");

  hello = lv_label_create(scr);
  lv_obj_set_width(hello, lv_pct(90));
  lv_label_set_long_mode(hello, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_align(hello, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_color(hello, LB_Style::accent, 0);
  lv_label_set_text(hello, "Tap a field to type");
  lv_obj_align(hello, LV_ALIGN_BOTTOM_MID, 0, -h / 4);

  kb = lv_keyboard_create(scr);                 // docks to the bottom by itself
  lv_obj_set_height(kb, h / 2);
  lv_obj_add_event_cb(kb, onKeyboard, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(kb, onKeyboard, LV_EVENT_CANCEL, nullptr);
  lv_obj_add_flag(kb, LV_OBJ_FLAG_HIDDEN);      // until a field is tapped
}

void loop() {
  LB_LVGL.loop();
}
