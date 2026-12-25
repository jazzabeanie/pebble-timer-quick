// PROTOTYPE (next-timer plugin). See plugin_sync.h.
#include "plugin_sync.h"
#include "utility.h"

#if SETTINGS_SYNC_FEATURE

#define KEY_NEXT_END     18 //< Epoch seconds (UTC)
#define KEY_READY_MS     19 //< Launch to first message from the phone
#define KEY_ACK_MS       20 //< Send to ACK, launch message
#define KEY_EXIT_ACK_MS  21 //< Send to ACK, last exit message (-1 = no ACK)

#define PERSIST_EXIT_ACK_KEY 59101
#define LAUNCH_OFFSET_S 120
#define EXIT_OFFSET_S 300
// Longer than the agreed 1 s limit, so that a slow ACK can still be measured
#define EXIT_WAIT_MS 3000
#define RETRY_MS 200

static uint64_t s_launch_ms = 0;
static uint64_t s_send_ms = 0;
static int32_t s_ready_ms = 0;
// A separate flag: a clock change can make the measured time negative
static bool s_ready = false;
static bool s_launch_in_flight = false;
static bool s_exiting = false;

static bool prv_send(int32_t offset_s) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) { return false; }
  dict_write_uint32(iter, KEY_NEXT_END, (uint32_t)(epoch() / 1000) + offset_s);
  dict_write_int32(iter, KEY_READY_MS, s_ready_ms);
  if (persist_exists(PERSIST_EXIT_ACK_KEY)) {
    dict_write_int32(iter, KEY_EXIT_ACK_MS, persist_read_int(PERSIST_EXIT_ACK_KEY));
  }
  s_send_ms = epoch();
  return app_message_outbox_send() == APP_MSG_OK;
}

static void prv_send_launch(void *data) {
  if (s_exiting) { return; }
  s_launch_in_flight = prv_send(LAUNCH_OFFSET_S);
  if (!s_launch_in_flight) {
    app_timer_register(RETRY_MS, prv_send_launch, NULL);
  }
}

static void prv_close(int32_t ack_ms) {
  persist_write_int(PERSIST_EXIT_ACK_KEY, ack_ms);
  APP_LOG(APP_LOG_LEVEL_INFO, "plugin_sync exit ack_ms=%d", (int)ack_ms);
  window_stack_pop_all(true);
}

static void prv_timeout(void *data) {
  prv_close(-1);
}

static void prv_outbox_sent(DictionaryIterator *iterator, void *context) {
  if (!dict_find(iterator, KEY_NEXT_END) && !dict_find(iterator, KEY_ACK_MS)) { return; }
  int32_t ack_ms = (int32_t)(epoch() - s_send_ms);
  if (s_exiting) {
    // An ACK of the launch message can arrive first: wait for the exit one
    if (s_launch_in_flight) {
      s_launch_in_flight = false;
      if (prv_send(EXIT_OFFSET_S)) { return; }
    }
    prv_close(ack_ms);
    return;
  }
  if (s_launch_in_flight) {
    s_launch_in_flight = false;
    APP_LOG(APP_LOG_LEVEL_INFO, "plugin_sync ready_ms=%d ack_ms=%d",
            (int)s_ready_ms, (int)ack_ms);
    DictionaryIterator *iter;
    if (app_message_outbox_begin(&iter) != APP_MSG_OK) { return; }
    dict_write_int32(iter, KEY_ACK_MS, ack_ms);
    app_message_outbox_send();
  }
}

static void prv_ignore_click(ClickRecognizerRef recognizer, void *context) {}

static void prv_ignore_click_config(void *context) {
  for (int button = 0; button < NUM_BUTTONS; button++) {
    window_single_click_subscribe((ButtonId)button, prv_ignore_click);
  }
}

void plugin_sync_init(void) {
  s_launch_ms = epoch();
  app_message_register_outbox_sent(prv_outbox_sent);
}

void plugin_sync_js_ready(void) {
  if (s_ready) { return; }
  s_ready = true;
  s_ready_ms = (int32_t)(epoch() - s_launch_ms);
  prv_send_launch(NULL);
}

bool plugin_sync_exit(Window *window) {
  if (s_exiting) { return true; }
  if (!s_ready || !connection_service_peek_pebble_app_connection()) {
    return false;
  }
  s_exiting = true;
  // With the launch message still in flight, its ACK sends the exit message
  if (!s_launch_in_flight && !prv_send(EXIT_OFFSET_S)) {
    s_exiting = false;
    return false;
  }
  window_set_click_config_provider(window, prv_ignore_click_config);
  app_timer_register(EXIT_WAIT_MS, prv_timeout, NULL);
  return true;
}

#endif  // SETTINGS_SYNC_FEATURE
