#include <pebble.h>
#include "settings.h"
#include "plugin_sync.h"

#define PERSIST_SETTINGS_VERSION 6
#define PERSIST_SETTINGS_VERSION_KEY 4342897
#define PERSIST_SETTINGS_KEY 58737

// Key 11 is used as a "request settings" signal from watch to phone.
// The phone responds with the full settings payload.
#define APPMSG_KEY_SHOW_INCREMENT_ICONS    0
#define APPMSG_KEY_SHOW_DIRECTION_ICON     1
#define APPMSG_KEY_SHOW_QUIT_ICON          2
#define APPMSG_KEY_SHOW_TO_BG_ICON         3
#define APPMSG_KEY_SHOW_EDIT_ICON          4
#define APPMSG_KEY_SHOW_PLAY_PAUSE_ICON    5
#define APPMSG_KEY_SHOW_DETAILS_ICON       6
#define APPMSG_KEY_SHOW_REPEAT_ENABLE_ICON 7
#define APPMSG_KEY_SHOW_ALARM_RESET_ICON   8
#define APPMSG_KEY_SHOW_SILENCE_ICON       9
#define APPMSG_KEY_SHOW_SNOOZE_ICON        10
#define APPMSG_KEY_REQUEST_SETTINGS        11
#define APPMSG_KEY_SWAP_BACK_AND_SELECT_LONG 12
#define APPMSG_KEY_MULTIPLE_TIMERS_ENABLED   13
#define APPMSG_KEY_VOICE_NAMING_ENABLED      14
#define APPMSG_KEY_LAP_STOPWATCH_ENABLED     15
#define APPMSG_KEY_SCREEN_ON_SECONDS         16
#define APPMSG_KEY_DOWN_EXTRA_SECONDS        17

// Bounds for the duration settings (seconds). Values outside are clamped so a
// stale/garbage payload can never wedge the display refresh.
#define SCREEN_ON_SECONDS_MIN   1
#define SCREEN_ON_SECONDS_MAX   3600
#define SCREEN_ON_SECONDS_DEF   10
#define DOWN_EXTRA_SECONDS_MIN  0    // 0 disables the Down extension
#define DOWN_EXTRA_SECONDS_MAX  3600
#define DOWN_EXTRA_SECONDS_DEF  60

typedef struct {
  bool show_increment_icons;
  bool show_direction_icon;
  bool show_quit_icon;
  bool show_to_bg_icon;
  bool show_edit_icon;
  bool show_play_pause_icon;
  bool show_details_icon;
  bool show_repeat_enable_icon;
  bool show_alarm_reset_icon;
  bool show_silence_icon;
  bool show_snooze_icon;
  bool swap_back_and_select_long;
  bool multiple_timers_enabled;
  bool voice_naming_enabled;
  bool lap_stopwatch_enabled;
  int32_t screen_on_seconds;
  int32_t down_extra_seconds;
} AppSettings;

static int32_t prv_clamp(int32_t v, int32_t lo, int32_t hi) {
  if (v < lo) { return lo; }
  if (v > hi) { return hi; }
  return v;
}

static AppSettings s_settings;

#if SETTINGS_SYNC_FEATURE
// Read a signed integer tuple regardless of the byte width the phone used.
static int32_t prv_tuple_int(const Tuple *t) {
  if (t->length >= 4) { return t->value->int32; }
  if (t->length == 2) { return t->value->int16; }
  return t->value->int8;
}

static SettingsChangeCallback s_change_callback;
static AppTimer *s_retry_timer = NULL;

static void prv_request_settings(void);

static void prv_retry_request(void *data) {
  s_retry_timer = NULL;
  prv_request_settings();
}

static void prv_outbox_failed(DictionaryIterator *iterator, AppMessageResult reason, void *context) {
  plugin_sync_outbox_failed(iterator, reason);
  // Only the settings request is retried
  if (!s_retry_timer && dict_find(iterator, APPMSG_KEY_REQUEST_SETTINGS)) {
    s_retry_timer = app_timer_register(1000, prv_retry_request, NULL);
  }
}

static void prv_request_settings(void) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) { return; }
  dict_write_int8(iter, APPMSG_KEY_REQUEST_SETTINGS, 1);
  app_message_outbox_send();
}

static void prv_inbox_received(DictionaryIterator *iterator, void *context) {
  bool changed = false;
  Tuple *t;
  plugin_sync_js_ready();

  #define HANDLE(key, field) \
    t = dict_find(iterator, key); \
    if (t) { s_settings.field = t->value->data[0] != 0; changed = true; }

  HANDLE(APPMSG_KEY_SHOW_INCREMENT_ICONS,    show_increment_icons)
  HANDLE(APPMSG_KEY_SHOW_DIRECTION_ICON,     show_direction_icon)
  HANDLE(APPMSG_KEY_SHOW_QUIT_ICON,          show_quit_icon)
  HANDLE(APPMSG_KEY_SHOW_TO_BG_ICON,         show_to_bg_icon)
  HANDLE(APPMSG_KEY_SHOW_EDIT_ICON,          show_edit_icon)
  HANDLE(APPMSG_KEY_SHOW_PLAY_PAUSE_ICON,    show_play_pause_icon)
  HANDLE(APPMSG_KEY_SHOW_DETAILS_ICON,       show_details_icon)
  HANDLE(APPMSG_KEY_SHOW_REPEAT_ENABLE_ICON, show_repeat_enable_icon)
  HANDLE(APPMSG_KEY_SHOW_ALARM_RESET_ICON,   show_alarm_reset_icon)
  HANDLE(APPMSG_KEY_SHOW_SILENCE_ICON,       show_silence_icon)
  HANDLE(APPMSG_KEY_SHOW_SNOOZE_ICON,        show_snooze_icon)
  HANDLE(APPMSG_KEY_SWAP_BACK_AND_SELECT_LONG, swap_back_and_select_long)
  HANDLE(APPMSG_KEY_MULTIPLE_TIMERS_ENABLED,   multiple_timers_enabled)
  HANDLE(APPMSG_KEY_VOICE_NAMING_ENABLED,      voice_naming_enabled)
  HANDLE(APPMSG_KEY_LAP_STOPWATCH_ENABLED,     lap_stopwatch_enabled)

  #undef HANDLE

  t = dict_find(iterator, APPMSG_KEY_SCREEN_ON_SECONDS);
  if (t) {
    s_settings.screen_on_seconds =
      prv_clamp(prv_tuple_int(t), SCREEN_ON_SECONDS_MIN, SCREEN_ON_SECONDS_MAX);
    changed = true;
  }
  t = dict_find(iterator, APPMSG_KEY_DOWN_EXTRA_SECONDS);
  if (t) {
    s_settings.down_extra_seconds =
      prv_clamp(prv_tuple_int(t), DOWN_EXTRA_SECONDS_MIN, DOWN_EXTRA_SECONDS_MAX);
    changed = true;
  }

  if (changed) {
    settings_save();
    if (s_change_callback) { s_change_callback(); }
  }
}
#endif  // SETTINGS_SYNC_FEATURE

bool settings_get_show_increment_icons(void)    { return s_settings.show_increment_icons; }
bool settings_get_show_direction_icon(void)     { return s_settings.show_direction_icon; }
bool settings_get_show_quit_icon(void)          { return s_settings.show_quit_icon; }
bool settings_get_show_to_bg_icon(void)         { return s_settings.show_to_bg_icon; }
bool settings_get_show_edit_icon(void)          { return s_settings.show_edit_icon; }
bool settings_get_show_play_pause_icon(void)    { return s_settings.show_play_pause_icon; }
bool settings_get_show_details_icon(void)       { return s_settings.show_details_icon; }
bool settings_get_show_repeat_enable_icon(void) { return s_settings.show_repeat_enable_icon; }
bool settings_get_show_alarm_reset_icon(void)   { return s_settings.show_alarm_reset_icon; }
bool settings_get_show_silence_icon(void)       { return s_settings.show_silence_icon; }
bool settings_get_show_snooze_icon(void)        { return s_settings.show_snooze_icon; }
bool settings_get_swap_back_and_select_long(void) { return s_settings.swap_back_and_select_long; }
bool settings_get_multiple_timers_enabled(void)   { return s_settings.multiple_timers_enabled; }
bool settings_get_voice_naming_enabled(void)      { return s_settings.voice_naming_enabled; }
bool settings_get_lap_stopwatch_enabled(void)     { return s_settings.lap_stopwatch_enabled; }

uint32_t settings_get_screen_on_seconds(void) {
  return (uint32_t)prv_clamp(s_settings.screen_on_seconds,
                             SCREEN_ON_SECONDS_MIN, SCREEN_ON_SECONDS_MAX);
}
uint32_t settings_get_down_extra_seconds(void) {
  return (uint32_t)prv_clamp(s_settings.down_extra_seconds,
                             DOWN_EXTRA_SECONDS_MIN, DOWN_EXTRA_SECONDS_MAX);
}

void settings_save(void) {
  persist_write_int(PERSIST_SETTINGS_VERSION_KEY, PERSIST_SETTINGS_VERSION);
  persist_write_data(PERSIST_SETTINGS_KEY, &s_settings, sizeof(s_settings));
}

void settings_init(SettingsChangeCallback on_change) {
#if SETTINGS_SYNC_FEATURE
  s_change_callback = on_change;
#endif
  s_settings = (AppSettings){
    .show_increment_icons    = true,
    .show_direction_icon     = true,
    .show_quit_icon          = true,
    .show_to_bg_icon         = true,
    .show_edit_icon          = true,
    .show_play_pause_icon    = true,
    .show_details_icon       = true,
    .show_repeat_enable_icon = true,
    .show_alarm_reset_icon   = true,
    .show_silence_icon       = true,
    .show_snooze_icon        = true,
    .swap_back_and_select_long = false,
    .multiple_timers_enabled   = true,
    .voice_naming_enabled      = true,
    .lap_stopwatch_enabled     = false,
    .screen_on_seconds         = SCREEN_ON_SECONDS_DEF,
    .down_extra_seconds        = DOWN_EXTRA_SECONDS_DEF,
  };
  if (persist_read_int(PERSIST_SETTINGS_VERSION_KEY) == PERSIST_SETTINGS_VERSION &&
      persist_exists(PERSIST_SETTINGS_KEY)) {
    persist_read_data(PERSIST_SETTINGS_KEY, &s_settings, sizeof(s_settings));
  }
  settings_save();
#if SETTINGS_SYNC_FEATURE
  app_message_open(app_message_inbox_size_maximum(), 128);
  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_outbox_failed(prv_outbox_failed);
  plugin_sync_init();
  prv_request_settings();
#endif
}
