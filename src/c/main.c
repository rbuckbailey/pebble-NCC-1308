#include <pebble.h>
#include <stdlib.h>

#define SETTINGS_KEY 1
#define NUM_WEATHER_ICONS 28

typedef struct {
  bool show_seconds;
  int idle_timeout_sec;
  bool idle_on_dnd;
  bool use_celsius;
  bool use_km;
  int step_goal;
  int temp_curr_f;
  int temp_high_f;
  int number_font_idx; // 0 = TNG_Credits, 1 = TNG_Monitors, 2 = DS9_Credits, 3 = Custom
  int clock_font_size; // 32, 48, or 60
  int weather_icon_idx;
  bool weather_icon_black;
} ClaySettings;

static ClaySettings s_settings;
static Window *s_main_window;
static Layer *s_canvas_layer;

// Bitmaps & Fonts
static GBitmap *s_lcars_bg, *s_idle_bg;
static GBitmap *s_icon_alarm, *s_icon_blue, *s_icon_dnd, *s_icon_lock;
static GBitmap *s_weather_bitmap = NULL;
static int s_loaded_weather_idx = -1;

static GFont s_font_day; // Always TNG_Monitors
static GFont s_font_60 = NULL;
static GFont s_font_48 = NULL;
static GFont s_font_32 = NULL;
static GFont s_font_22 = NULL;
static GFont s_font_18 = NULL;
static GFont s_font_16 = NULL;
static int s_loaded_font_idx = -1;

static const uint32_t WEATHER_RES_IDS[NUM_WEATHER_ICONS] = {
  RESOURCE_ID_IMAGE_WEATHER_0,  RESOURCE_ID_IMAGE_WEATHER_1,
  RESOURCE_ID_IMAGE_WEATHER_2,  RESOURCE_ID_IMAGE_WEATHER_3,
  RESOURCE_ID_IMAGE_WEATHER_4,  RESOURCE_ID_IMAGE_WEATHER_5,
  RESOURCE_ID_IMAGE_WEATHER_6,  RESOURCE_ID_IMAGE_WEATHER_7,
  RESOURCE_ID_IMAGE_WEATHER_8,  RESOURCE_ID_IMAGE_WEATHER_9,
  RESOURCE_ID_IMAGE_WEATHER_10, RESOURCE_ID_IMAGE_WEATHER_11,
  RESOURCE_ID_IMAGE_WEATHER_12, RESOURCE_ID_IMAGE_WEATHER_13,
  RESOURCE_ID_IMAGE_WEATHER_14, RESOURCE_ID_IMAGE_WEATHER_15,
  RESOURCE_ID_IMAGE_WEATHER_16, RESOURCE_ID_IMAGE_WEATHER_17,
  RESOURCE_ID_IMAGE_WEATHER_18, RESOURCE_ID_IMAGE_WEATHER_19,
  RESOURCE_ID_IMAGE_WEATHER_20, RESOURCE_ID_IMAGE_WEATHER_21,
  RESOURCE_ID_IMAGE_WEATHER_22, RESOURCE_ID_IMAGE_WEATHER_23,
  RESOURCE_ID_IMAGE_WEATHER_24, RESOURCE_ID_IMAGE_WEATHER_25,
  RESOURCE_ID_IMAGE_WEATHER_26, RESOURCE_ID_IMAGE_WEATHER_27
};

// State
static bool s_is_idle = false;
static bool s_bt_connected = true;
static uint8_t s_battery_pct = 100;
static AppTimer *s_idle_timer = NULL;

// Text Buffers
static char s_time_buf[8];
static char s_day_buf[8];
static char s_month_buf[4];
static char s_date_buf[4];
static char s_idle_date_buf[12];
static char s_weather_buf[16];
static char s_active_buf[16];
static char s_hr_buf[12];
static char s_steps_buf[12];
static char s_dist_buf[16];

// 10 Pip Coordinates along Top Battery Arc (260x260 grid)
static const GPoint s_batt_pips[10] = {
  {68, 26}, {76, 21}, {84, 17}, {93, 13}, {102, 10},
  {111, 8}, {120, 6}, {129, 4}, {138, 3}, {147, 2}
};

// 10 Pip Coordinates along Bottom Step-Goal Arc (260x260 grid)
static const GPoint s_step_pips[10] = {
  {113, 249}, {122, 248}, {131, 247}, {140, 245}, {149, 243},
  {158, 241}, {167, 238}, {176, 234}, {184, 230}, {192, 225}
};

static void update_tick_subscription(void);
static void schedule_idle_timer(void);

// Checks if (x, y) on s_lcars_bg is non-black / opaque LCARS artwork so pips mask cleanly
static bool bg_has_artwork_at(int x, int y) {
  if (!s_lcars_bg || x < 0 || x >= 260 || y < 0 || y >= 260) return false;
  GBitmapDataRowInfo row = gbitmap_get_data_row_info(s_lcars_bg, y);
  if (x < row.min_x || x > row.max_x) return false;

  GBitmapFormat fmt = gbitmap_get_format(s_lcars_bg);
  if (fmt == GBitmapFormat8Bit) {
    GColor pixel = (GColor){ .argb = row.data[x] };
    return (pixel.a > 0) && ((pixel.argb & 0x3F) != 0);
  }
  return true;
}

static void request_weather_from_phone(void) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_uint8(iter, MESSAGE_KEY_KEY_WEATHER_ICON, 1);
    app_message_outbox_send();
  }
}

// Draws a pip rectangle masked strictly to non-black pixels of s_lcars_bg
static void draw_masked_pip(GContext *ctx, GRect rect, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  for (int py = rect.origin.y; py < rect.origin.y + rect.size.h; py++) {
    for (int px = rect.origin.x; px < rect.origin.x + rect.size.w; px++) {
      bool is_corner = (px == rect.origin.x || px == rect.origin.x + rect.size.w - 1) &&
                       (py == rect.origin.y || py == rect.origin.y + rect.size.h - 1);
      if (!is_corner && bg_has_artwork_at(px, py)) {
        graphics_draw_pixel(ctx, GPoint(px, py));
      }
    }
  }
}

#define CUSTOM_GLYPH_BASE_KEY 20
#define NUM_CUSTOM_GLYPHS 11 // '0'-'9', ':'
#define MAX_GLYPH_BYTES 384

typedef struct {
  uint8_t width;
  uint8_t height;
  uint8_t row_bytes;
  uint8_t data[MAX_GLYPH_BYTES];
} CustomGlyph;

static CustomGlyph s_custom_glyphs[NUM_CUSTOM_GLYPHS];
static bool s_has_custom_font = false;

static void load_custom_glyphs_from_persist(void) {
  int valid_count = 0;
  for (int i = 0; i < NUM_CUSTOM_GLYPHS; i++) {
    if (persist_exists(CUSTOM_GLYPH_BASE_KEY + i)) {
      persist_read_data(CUSTOM_GLYPH_BASE_KEY + i, &s_custom_glyphs[i], sizeof(CustomGlyph));
      if (s_custom_glyphs[i].width > 0 && s_custom_glyphs[i].height > 0) {
        valid_count++;
      }
    }
  }
  s_has_custom_font = (valid_count == NUM_CUSTOM_GLYPHS);
}

static int char_to_custom_idx(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c == ':') return 10;
  return -1;
}

// Draws s_time_buf centered inside target_rect using the imported 1-bit font glyphs (32, 48, or 60px)
static void draw_custom_clock_text(GContext *ctx, const char *str, GRect target_rect, int target_size) {
  if (target_size != 32 && target_size != 48 && target_size != 60) target_size = 60;

  int total_w = 0;
  int spacing = (target_size == 32) ? 2 : (target_size == 48) ? 2 : 3;

  for (int i = 0; str[i]; i++) {
    int gidx = char_to_custom_idx(str[i]);
    if (gidx >= 0) {
      int gw = (s_custom_glyphs[gidx].width * target_size) / 60;
      total_w += gw + (str[i + 1] ? spacing : 0);
    }
  }

  int cur_x = target_rect.origin.x + (target_rect.size.w - total_w) / 2;
  int cur_y = target_rect.origin.y + (target_rect.size.h - target_size) / 2;

  graphics_context_set_stroke_color(ctx, GColorWhite);

  for (int i = 0; str[i]; i++) {
    int gidx = char_to_custom_idx(str[i]);
    if (gidx < 0) continue;

    CustomGlyph *g = &s_custom_glyphs[gidx];
    int draw_w = (g->width * target_size) / 60;
    int draw_h = (g->height * target_size) / 60;

    for (int dy = 0; dy < draw_h; dy++) {
      int sy = (dy * 60) / target_size;
      if (sy >= g->height) sy = g->height - 1;
      for (int dx = 0; dx < draw_w; dx++) {
        int sx = (dx * 60) / target_size;
        if (sx >= g->width) sx = g->width - 1;
        uint8_t byte_val = g->data[sy * g->row_bytes + (sx >> 3)];
        if (byte_val & (1 << (sx & 7))) {
          graphics_draw_pixel(ctx, GPoint(cur_x + dx, cur_y + dy));
        }
      }
    }
    cur_x += draw_w + spacing;
  }
}

static void unload_number_fonts(void) {
  if (s_font_60) { fonts_unload_custom_font(s_font_60); s_font_60 = NULL; }
  if (s_font_48) { fonts_unload_custom_font(s_font_48); s_font_48 = NULL; }
  if (s_font_32) { fonts_unload_custom_font(s_font_32); s_font_32 = NULL; }
  if (s_font_22) { fonts_unload_custom_font(s_font_22); s_font_22 = NULL; }
  if (s_font_18) { fonts_unload_custom_font(s_font_18); s_font_18 = NULL; }
  if (s_font_16) { fonts_unload_custom_font(s_font_16); s_font_16 = NULL; }
  s_loaded_font_idx = -1;
}

static void load_number_fonts(int idx) {
  if (idx < 0 || idx > 3) idx = 0;
  int lookup_idx = (idx == 3) ? 0 : idx; // Custom imported clock falls back to Krupper for small labels
  if (lookup_idx == s_loaded_font_idx && s_font_60 && s_font_48 && s_font_32 &&
      s_font_22 && s_font_18 && s_font_16) return;

  unload_number_fonts();

  static const uint32_t font_resource_ids[3][6] = {
    { RESOURCE_ID_FONT_KRUPPER_16, RESOURCE_ID_FONT_KRUPPER_18,
      RESOURCE_ID_FONT_KRUPPER_22, RESOURCE_ID_FONT_KRUPPER_32,
      RESOURCE_ID_FONT_KRUPPER_48, RESOURCE_ID_FONT_KRUPPER_60 },
    { RESOURCE_ID_FONT_MONITORS_16, RESOURCE_ID_FONT_MONITORS_18,
      RESOURCE_ID_FONT_MONITORS_22, RESOURCE_ID_FONT_MONITORS_32,
      RESOURCE_ID_FONT_MONITORS_48, RESOURCE_ID_FONT_MONITORS_60 },
    { RESOURCE_ID_FONT_LCARS_16, RESOURCE_ID_FONT_LCARS_18,
      RESOURCE_ID_FONT_LCARS_22, RESOURCE_ID_FONT_LCARS_32,
      RESOURCE_ID_FONT_LCARS_48, RESOURCE_ID_FONT_LCARS_60 }
  };
  const uint32_t *resources = font_resource_ids[lookup_idx];
  s_font_16 = fonts_load_custom_font(resource_get_handle(resources[0]));
  s_font_18 = fonts_load_custom_font(resource_get_handle(resources[1]));
  s_font_22 = fonts_load_custom_font(resource_get_handle(resources[2]));
  s_font_32 = fonts_load_custom_font(resource_get_handle(resources[3]));
  s_font_48 = fonts_load_custom_font(resource_get_handle(resources[4]));
  s_font_60 = fonts_load_custom_font(resource_get_handle(resources[5]));
  s_loaded_font_idx = lookup_idx;
}

static bool s_loaded_weather_black = false;

static void invert_bitmap_rgb_in_place(GBitmap *bmp) {
  if (!bmp || gbitmap_get_format(bmp) != GBitmapFormat8Bit) return;
  GRect bounds = gbitmap_get_bounds(bmp);
  for (int y = bounds.origin.y; y < bounds.origin.y + bounds.size.h; y++) {
    GBitmapDataRowInfo row = gbitmap_get_data_row_info(bmp, y);
    for (int x = row.min_x; x <= row.max_x; x++) {
      uint8_t argb = row.data[x];
      uint8_t alpha = argb & 0xC0;
      if (alpha > 0) {
        // Invert the 6 RGB bits while keeping the 2 alpha bits intact
        row.data[x] = alpha | (~argb & 0x3F);
      }
    }
  }
}

static void load_weather_bitmap(int idx, bool black) {
  if (idx < 0 || idx >= NUM_WEATHER_ICONS) idx = 0;
  if (idx == s_loaded_weather_idx && black == s_loaded_weather_black && s_weather_bitmap) return;

  if (s_weather_bitmap) {
    gbitmap_destroy(s_weather_bitmap);
    s_weather_bitmap = NULL;
  }
  s_weather_bitmap = gbitmap_create_with_resource(WEATHER_RES_IDS[idx]);
  if (s_weather_bitmap && black) {
    invert_bitmap_rgb_in_place(s_weather_bitmap);
  }
  s_loaded_weather_idx = idx;
  s_loaded_weather_black = black;
}

static void default_settings(void) {
  s_settings.show_seconds = true;
  s_settings.idle_timeout_sec = 12;
  s_settings.idle_on_dnd = true;
  s_settings.use_celsius = false;
  s_settings.use_km = false;
  s_settings.step_goal = 10000;
  s_settings.temp_curr_f = 42;
  s_settings.temp_high_f = 69;
  s_settings.weather_icon_idx = 1;
  s_settings.number_font_idx = 0;
  s_settings.clock_font_size = 60;
  s_settings.weather_icon_black = false;
}

static void load_settings(void) {
  default_settings();
  persist_read_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
  if (s_settings.clock_font_size != 32 && s_settings.clock_font_size != 48 &&
      s_settings.clock_font_size != 60) {
    s_settings.clock_font_size = 60;
  }
}

static void save_settings(void) {
  persist_write_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
}

static void set_idle_mode(bool idle) {
  if (s_is_idle == idle) return;
  s_is_idle = idle;
  update_tick_subscription();
  if (s_canvas_layer) layer_mark_dirty(s_canvas_layer);
}

static void idle_timer_callback(void *data) {
  s_idle_timer = NULL;
  if (s_settings.idle_timeout_sec > 0) {
    set_idle_mode(true);
  }
}

static void schedule_idle_timer(void) {
  if (s_idle_timer) {
    app_timer_cancel(s_idle_timer);
    s_idle_timer = NULL;
  }
  if (s_settings.idle_on_dnd && quiet_time_is_active()) {
    set_idle_mode(true);
    return;
  }
  if (s_settings.idle_timeout_sec > 0) {
    s_idle_timer = app_timer_register(s_settings.idle_timeout_sec * 1000, idle_timer_callback, NULL);
  }
}

static void wake_watchface(void) {
  set_idle_mode(false);
  schedule_idle_timer();
}

static void backlight_handler(bool on) {
  if (on) {
    wake_watchface();
  }
}

static void tap_handler(AccelAxisType axis, int32_t direction) {
  wake_watchface();
}

static void focus_handler(bool in_focus) {
  if (in_focus) {
    wake_watchface();
  }
}

static void update_health_and_weather(void) {
  int steps = (int)health_service_sum_today(HealthMetricStepCount);
  int active_min = (int)(health_service_sum_today(HealthMetricActiveSeconds) / 60);
  int dist_meters = (int)health_service_sum_today(HealthMetricWalkedDistanceMeters);
  int hr = (int)health_service_peek_current_value(HealthMetricHeartRateBPM);

  snprintf(s_steps_buf, sizeof(s_steps_buf), "%d", steps);
  snprintf(s_active_buf, sizeof(s_active_buf), "%dm", active_min);

  if (hr > 0) {
    snprintf(s_hr_buf, sizeof(s_hr_buf), "%d", hr);
  } else {
    snprintf(s_hr_buf, sizeof(s_hr_buf), "--");
  }

  if (s_settings.use_km) {
    int km_x100 = dist_meters / 10;
    snprintf(s_dist_buf, sizeof(s_dist_buf), "%d.%02dK", km_x100 / 100, km_x100 % 100);
  } else {
    int mi_x100 = (int)((dist_meters * 100L) / 1609);
    snprintf(s_dist_buf, sizeof(s_dist_buf), "%d.%02dM", mi_x100 / 100, mi_x100 % 100);
  }

  int c_temp = s_settings.use_celsius ? ((s_settings.temp_curr_f - 32) * 5 / 9) : s_settings.temp_curr_f;
  int h_temp = s_settings.use_celsius ? ((s_settings.temp_high_f - 32) * 5 / 9) : s_settings.temp_high_f;
  snprintf(s_weather_buf, sizeof(s_weather_buf), "%d°/%d°", c_temp, h_temp);
  load_weather_bitmap(s_settings.weather_icon_idx, s_settings.weather_icon_black);
}

static void update_time_strings(struct tm *tick_time) {
  strftime(s_time_buf, sizeof(s_time_buf), clock_is_24h_style() ? "%H:%M" : "%I:%M", tick_time);
  strftime(s_day_buf, sizeof(s_day_buf), "%a", tick_time);
  for (int i = 0; s_day_buf[i]; i++) {
    if (s_day_buf[i] >= 'a' && s_day_buf[i] <= 'z') s_day_buf[i] -= 32;
  }
  strftime(s_month_buf, sizeof(s_month_buf), "%m", tick_time);
  strftime(s_date_buf, sizeof(s_date_buf), "%d", tick_time);
  strftime(s_idle_date_buf, sizeof(s_idle_date_buf), "%m/%d", tick_time);
}

static void draw_seconds_dial(GContext *ctx, GPoint center, int radius, int sec) {
  graphics_context_set_fill_color(ctx, GColorChromeYellow);
  graphics_fill_circle(ctx, center, radius);

  int32_t angle = (TRIG_MAX_ANGLE * sec) / 60;
  GPoint tip = {
    .x = center.x + (sin_lookup(angle) * (radius - 2) / TRIG_MAX_RATIO),
    .y = center.y - (cos_lookup(angle) * (radius - 2) / TRIG_MAX_RATIO)
  };
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_line(ctx, center, tip);
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_compositing_mode(ctx, GCompOpSet);

  bool is_32 = (s_settings.clock_font_size == 32);
  bool is_48 = (s_settings.clock_font_size == 48);
  GFont clock_font = is_32 ? s_font_32 : is_48 ? s_font_48 : s_font_60;

  if (s_is_idle) {
    GRect idle_bg_rect = GRect(bounds.origin.x, bounds.origin.y + 5, bounds.size.w, bounds.size.h);
    if (s_idle_bg) {
      graphics_draw_bitmap_in_rect(ctx, s_idle_bg, idle_bg_rect);
    }
    graphics_context_set_text_color(ctx, GColorWhite);
    graphics_draw_text(ctx, s_day_buf, s_font_32, GRect(68, 64, 124, 22),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);

    GRect idle_time_rect = is_32 ? GRect(68, 108, 124, 40) :
                           is_48 ? GRect(64, 103, 132, 54) : GRect(32, 90, 200, 72);
    if (s_settings.number_font_idx == 3 && s_has_custom_font) {
      draw_custom_clock_text(ctx, s_time_buf, idle_time_rect, s_settings.clock_font_size);
    } else {
      graphics_draw_text(ctx, s_time_buf, clock_font, idle_time_rect,
                         GTextOverflowModeFill, GTextAlignmentCenter, NULL);
    }

    // date at bottom
    graphics_draw_text(ctx, s_idle_date_buf, s_font_32, GRect(68, 160, 124, 26),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
    return;
  }

  // --- ACTIVE LCARS TELEMETRY SCREEN ---
  if (s_lcars_bg) {
    graphics_draw_bitmap_in_rect(ctx, s_lcars_bg, bounds);
  }

  // 1. Top Battery Pips (Dark Purple, masked to background)
  int lit_batt = (s_battery_pct + 5) / 10;
  if (lit_batt > 10) lit_batt = 10;
  if (lit_batt < 0) lit_batt = 0;
  for (int i = 0; i < lit_batt; i++) {
    draw_masked_pip(ctx, GRect(s_batt_pips[i].x, s_batt_pips[i].y, 4, 13), GColorImperialPurple);
  }

  // 2. Bottom Step-Goal Pips (Cyan, masked to background)
  int steps = (int)health_service_sum_today(HealthMetricStepCount);
  int goal = s_settings.step_goal > 0 ? s_settings.step_goal : 10000;
  int lit_steps = (steps * 10) / goal;
  if (lit_steps > 10) lit_steps = 10;
  if (lit_steps < 0) lit_steps = 0;
  for (int i = 0; i < lit_steps; i++) {
    draw_masked_pip(ctx, GRect(s_step_pips[i].x, s_step_pips[i].y, 4, 13), GColorCyan);
  }

  // 3. Top-Right Status Icons (DND, Bluetooth, Lock, Optional Seconds Dial)
  if (quiet_time_is_active() && s_icon_dnd) {
    graphics_draw_bitmap_in_rect(ctx, s_icon_dnd, GRect(158, 14, 22, 22));
  }

  if (s_bt_connected && s_icon_blue) {
    graphics_draw_bitmap_in_rect(ctx, s_icon_blue, GRect(189, 26, 24, 24));
  }

//  if (s_icon_lock) {
//    graphics_draw_bitmap_in_rect(ctx, s_icon_lock, GRect(212, 54, 24, 24));
//  }

  if (s_settings.show_seconds) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    draw_seconds_dial(ctx, GPoint(182, 61), 14, t->tm_sec);
  }

// 4. Weather Icon + Temperature Readout (Top Left)
  if (s_weather_bitmap) {
    graphics_draw_bitmap_in_rect(ctx, s_weather_bitmap, GRect(23, 54, 26, 26));
  }
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, s_weather_buf, s_font_22, GRect(58, 56, 98, 26),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // 5. Center Frame: Alarm Bell, Main Time, Day/Month/Date Stack
  if (s_icon_alarm) {
     graphics_draw_bitmap_in_rect(ctx, s_icon_alarm, GRect(10, 88, 22, 22));
   }
  GRect active_time_rect = is_32 ? GRect(54, 103, 150, 40) :
                           is_48 ? GRect(42, 96, 174, 54) : GRect(32, 90, 200, 72);
  if (s_settings.number_font_idx == 3 && s_has_custom_font) {
    draw_custom_clock_text(ctx, s_time_buf, active_time_rect, s_settings.clock_font_size);
  } else {
    graphics_draw_text(ctx, s_time_buf, clock_font, active_time_rect,
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  }

  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, s_day_buf, s_font_day, GRect(222, 92, 36, 20),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);

  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, s_month_buf, s_font_22, GRect(218, 108, 40, 18),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, s_date_buf, s_font_22, GRect(218, 126, 40, 18),
                     GTextOverflowModeFill, GTextAlignmentCenter, NULL);

  // 6. Bottom Telemetry (Active Minutes, HR, Steps, Distance)
  graphics_draw_text(ctx, s_active_buf, s_font_22, GRect(52, 182, 70, 24),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, s_hr_buf, s_font_22, GRect(76, 212, 54, 24),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);

  graphics_draw_text(ctx, s_steps_buf, s_font_22, GRect(128, 182, 72, 24),
                     GTextOverflowModeFill, GTextAlignmentRight, NULL);
  graphics_draw_text(ctx, s_dist_buf, s_font_22, GRect(116, 212, 74, 24),
                     GTextOverflowModeFill, GTextAlignmentRight, NULL);
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  if (units_changed & MINUTE_UNIT) {
    if (tick_time->tm_min == 0 || tick_time->tm_min == 30) {
      request_weather_from_phone();
    }
    update_time_strings(tick_time);
    update_health_and_weather();
    if (s_settings.idle_on_dnd && quiet_time_is_active()) {
      set_idle_mode(true);
    }
  }
  layer_mark_dirty(s_canvas_layer);
}

static void update_tick_subscription(void) {
  tick_timer_service_unsubscribe();
  if (!s_is_idle && s_settings.show_seconds) {
    tick_timer_service_subscribe(SECOND_UNIT, tick_handler);
  } else {
    tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  }
}

static void battery_handler(BatteryChargeState state) {
  s_battery_pct = state.charge_percent;
  if (!s_is_idle) layer_mark_dirty(s_canvas_layer);
}

static void bt_handler(bool connected) {
  s_bt_connected = connected;
  if (!s_is_idle) layer_mark_dirty(s_canvas_layer);
}

static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  Tuple *t;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TEMP_CURR))) s_settings.temp_curr_f = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_TEMP_HIGH))) s_settings.temp_high_f = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_WEATHER_ICON))) s_settings.weather_icon_idx = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_SHOW_SECONDS))) s_settings.show_seconds = t->value->int32 == 1;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_IDLE_TIMEOUT))) s_settings.idle_timeout_sec = t->value->int32;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_IDLE_ON_DND))) s_settings.idle_on_dnd = t->value->int32 == 1;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_USE_CELSIUS))) s_settings.use_celsius = t->value->int32 == 1;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_USE_KM))) s_settings.use_km = t->value->int32 == 1;
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_STEP_GOAL))) s_settings.step_goal = t->value->int32 * 1000;

  if ((t = dict_find(iter, MESSAGE_KEY_KEY_NUMBER_FONT))) {
    s_settings.number_font_idx = (t->type == TUPLE_CSTRING) ? atoi(t->value->cstring) : (int)t->value->int32;
  }
  if ((t = dict_find(iter, MESSAGE_KEY_KEY_CLOCK_FONT_SIZE))) {
    s_settings.clock_font_size = (t->type == TUPLE_CSTRING) ? atoi(t->value->cstring) : (int)t->value->int32;
  }
 if ((t = dict_find(iter, MESSAGE_KEY_KEY_WEATHER_ICON_BLACK))) {
  s_settings.weather_icon_black = t->value->int32 == 1;
 }
  Tuple *t_gidx = dict_find(iter, MESSAGE_KEY_KEY_CUSTOM_GLYPH_IDX);
  Tuple *t_gmeta = dict_find(iter, MESSAGE_KEY_KEY_CUSTOM_GLYPH_META);
  Tuple *t_gdata = dict_find(iter, MESSAGE_KEY_KEY_CUSTOM_GLYPH_DATA);
  if (t_gidx && t_gmeta && t_gdata) {
    int gidx = (int)t_gidx->value->int32;
    if (gidx >= 0 && gidx < NUM_CUSTOM_GLYPHS) {
      uint32_t meta = (uint32_t)t_gmeta->value->int32;
      s_custom_glyphs[gidx].width = meta & 0xFF;
      s_custom_glyphs[gidx].height = (meta >> 8) & 0xFF;
      s_custom_glyphs[gidx].row_bytes = (meta >> 16) & 0xFF;
      int len = t_gdata->length < MAX_GLYPH_BYTES ? t_gdata->length : MAX_GLYPH_BYTES;
      memset(s_custom_glyphs[gidx].data, 0, MAX_GLYPH_BYTES);
      memcpy(s_custom_glyphs[gidx].data, t_gdata->value->data, len);
      persist_write_data(CUSTOM_GLYPH_BASE_KEY + gidx, &s_custom_glyphs[gidx], sizeof(CustomGlyph));
    }
  }

  if (dict_find(iter, MESSAGE_KEY_KEY_CUSTOM_FONT_READY)) {
    s_has_custom_font = true;
    layer_mark_dirty(s_canvas_layer);
  }
  load_number_fonts(s_settings.number_font_idx);

  save_settings();
  update_health_and_weather();
  update_tick_subscription();
  schedule_idle_timer();
  layer_mark_dirty(s_canvas_layer);
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_lcars_bg = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_BACKGROUND);
  s_idle_bg = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_IDLE_SCREEN);
  s_icon_alarm = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SYS_ALARM);
  s_icon_blue = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SYS_BLUE);
  s_icon_dnd = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SYS_DND);
  s_icon_lock = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SYS_LOCK);

  s_font_day = fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_MONITORS_18));
  load_number_fonts(s_settings.number_font_idx);
  load_weather_bitmap(s_settings.weather_icon_idx, s_settings.weather_icon_black);

  s_canvas_layer = layer_create(bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(root, s_canvas_layer);
}

static void window_unload(Window *window) {
  layer_destroy(s_canvas_layer);
  gbitmap_destroy(s_lcars_bg);
  gbitmap_destroy(s_idle_bg);
  gbitmap_destroy(s_icon_alarm);
  gbitmap_destroy(s_icon_blue);
  gbitmap_destroy(s_icon_dnd);
  gbitmap_destroy(s_icon_lock);
  if (s_weather_bitmap) gbitmap_destroy(s_weather_bitmap);
  fonts_unload_custom_font(s_font_day);
  unload_number_fonts();
}

static void init(void) {
  load_settings();
  load_custom_glyphs_from_persist();
  s_main_window = window_create();
  window_set_window_handlers(s_main_window, (WindowHandlers){
    .load = window_load,
    .unload = window_unload
  });
  window_stack_push(s_main_window, true);

  time_t now = time(NULL);
  update_time_strings(localtime(&now));
  update_health_and_weather();

  s_battery_pct = battery_state_service_peek().charge_percent;
  s_bt_connected = connection_service_peek_pebble_app_connection();

  battery_state_service_subscribe(battery_handler);
  connection_service_subscribe((ConnectionHandlers){ .pebble_app_connection_handler = bt_handler });
  backlight_service_subscribe(backlight_handler);
  accel_tap_service_subscribe(tap_handler);
  app_focus_service_subscribe_handlers((AppFocusHandlers){ .did_focus = focus_handler });

  app_message_register_inbox_received(inbox_received_handler);
  app_message_open(512, 64);

  update_tick_subscription();
  schedule_idle_timer();
}

static void deinit(void) {
  if (s_idle_timer) app_timer_cancel(s_idle_timer);
  tick_timer_service_unsubscribe();
  battery_state_service_unsubscribe();
  connection_service_unsubscribe();
  backlight_service_unsubscribe();
  accel_tap_service_unsubscribe();
  app_focus_service_unsubscribe();
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}