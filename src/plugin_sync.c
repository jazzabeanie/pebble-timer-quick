//! @file plugin_sync.c
//! @brief Sends the next timer end time to the phone. See plugin_sync.h.

#include "plugin_sync.h"
#include "main.h"
#include "timer.h"
#include "timer_list.h"
#include "utility.h"

#if SETTINGS_SYNC_FEATURE

#define KEY_NEXT_TIMER_END 18 //< Epoch seconds (UTC) of the next end, 0 = none
#define PERSIST_CONFIRMED_END_KEY 59102 //< The last value the phone acknowledged
#define PERSIST_NEEDS_SYNC_KEY 59103    //< A send has no ACK yet

#define BUSY_RETRY_MS 100
#define FAILED_RETRY_MS 1000
#define FAILED_RETRY_EXIT_MS 100
#define MAX_RETRIES 3 //< Retries of one value, outside an exit wait

static bool s_ready = false;     //< PKJS has sent a message
static bool s_in_flight = false; //< Our message is in the outbox
static bool s_exiting = false;
static bool s_exit_deleted = false;
static uint32_t s_sent_end = 0;
static uint8_t s_failures = 0;
static AppTimer *s_retry_timer = NULL;
static AppTimer *s_exit_timer = NULL;

static void prv_send(void);
static void prv_finish_exit(void);

// The end of the earliest running countdown. It comes from the stored start and
// length, so it does not change between two calls.
static uint32_t prv_next_end(void) {
  int8_t slot = timer_next_ending_slot(timer_running_countdown_mask());
  if (slot < 0) {
    return 0;
  }
  return (uint32_t)((timer_slots[slot].start_ms + timer_slots[slot].length_ms) / MSEC_IN_SEC);
}

// True if the phone does not have this value
static bool prv_unconfirmed(uint32_t end) {
  if (persist_exists(PERSIST_NEEDS_SYNC_KEY)) {
    return true;
  }
  uint32_t confirmed = (uint32_t)persist_read_int(PERSIST_CONFIRMED_END_KEY);
  if (end == 0) {
    // A time that has passed already means "no timer" to the plugin
    return confirmed > (uint32_t)(epoch() / MSEC_IN_SEC);
  }
  return end != confirmed;
}

static void prv_cancel_retry(void) {
  if (s_retry_timer) {
    app_timer_cancel(s_retry_timer);
    s_retry_timer = NULL;
  }
}

static void prv_retry_callback(void *data) {
  s_retry_timer = NULL;
  if (s_exiting) {
    prv_send();
  } else {
    plugin_sync_update();
  }
}

static void prv_retry(uint32_t delay_ms) {
  prv_cancel_retry();
  s_retry_timer = app_timer_register(delay_ms, prv_retry_callback, NULL);
}

// Send the current value, if the phone does not have it
static void prv_send(void) {
  if (!s_ready || s_in_flight) {
    return;
  }
  uint32_t end = prv_next_end();
  if (!prv_unconfirmed(end) || !connection_service_peek_pebble_app_connection()) {
    return;
  }
  if (end != s_sent_end) {
    s_failures = 0;
  } else if (!s_exiting && s_failures > MAX_RETRIES) {
    return;
  }
  // Set before the send: if the app is killed now, the next launch sends again
  persist_write_int(PERSIST_NEEDS_SYNC_KEY, 1);
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) {
    // A settings message is in the outbox
    prv_retry(BUSY_RETRY_MS);
    return;
  }
  dict_write_uint32(iter, KEY_NEXT_TIMER_END, end);
  s_sent_end = end;
  if (app_message_outbox_send() != APP_MSG_OK) {
    prv_retry(BUSY_RETRY_MS);
    return;
  }
  s_in_flight = true;
}

static void prv_outbox_sent(DictionaryIterator *iterator, void *context) {
  if (!dict_find(iterator, KEY_NEXT_TIMER_END)) {
    return;
  }
  s_in_flight = false;
  s_failures = 0;
  persist_write_int(PERSIST_CONFIRMED_END_KEY, (int32_t)s_sent_end);
  persist_delete(PERSIST_NEEDS_SYNC_KEY);
  if (!s_exiting) {
    // The value can have changed while the message was in flight
    plugin_sync_update();
  } else if (prv_unconfirmed(prv_next_end())) {
    prv_send();
  } else {
    prv_finish_exit();
  }
}

void plugin_sync_outbox_failed(DictionaryIterator *iterator, AppMessageResult reason) {
  if (!dict_find(iterator, KEY_NEXT_TIMER_END)) {
    return;
  }
  s_in_flight = false;
  // The connection check can say "connected" for a while after the phone has
  // gone. The failed send knows better: do not wait. The next launch sends.
  if (s_exiting && reason == APP_MSG_NOT_CONNECTED) {
    prv_finish_exit();
    return;
  }
  if (s_failures <= MAX_RETRIES) {
    s_failures++;
  }
  if (s_exiting) {
    prv_retry(FAILED_RETRY_EXIT_MS);
  } else if (s_failures <= MAX_RETRIES) {
    prv_retry(FAILED_RETRY_MS);
  }
}

void plugin_sync_init(void) {
  app_message_register_outbox_sent(prv_outbox_sent);
}

void plugin_sync_js_ready(void) {
  if (s_ready) {
    return;
  }
  s_ready = true;
  if (s_exiting) {
    prv_send();
  } else {
    plugin_sync_update();
  }
}

void plugin_sync_update(void) {
  // A pending retry sends the value
  if (s_exiting || s_retry_timer) {
    return;
  }
  // During an edit the value changes with each press: wait for the result
  if (!timer_list_is_on_top() && main_get_control_mode() != ControlModeCounting) {
    return;
  }
  prv_send();
}

static void prv_close_window(void) {
  if (s_exit_timer) {
    app_timer_cancel(s_exit_timer);
    s_exit_timer = NULL;
  }
  prv_cancel_retry();
  s_exiting = false;
}

static void prv_finish_exit(void) {
  prv_close_window();
  // A countdown that ended during the wait keeps the app open
  if (!main_sync_exit_done()) {
    window_stack_pop_all(true);
  }
}

static void prv_exit_timeout(void *data) {
  s_exit_timer = NULL;
  prv_finish_exit();
}

static void prv_ignore_click(ClickRecognizerRef recognizer, void *context) {}

// A single click on Back also stops the system from closing the app
static void prv_ignore_click_config(void *context) {
  for (int button = 0; button < NUM_BUTTONS; button++) {
    window_single_click_subscribe((ButtonId)button, prv_ignore_click);
  }
}

bool plugin_sync_exit(Window *window, bool deleted) {
  if (s_exiting) {
    return true;
  }
  // With no ACK now, the next launch compares the values and sends
  if (!connection_service_peek_pebble_app_connection() || !prv_unconfirmed(prv_next_end())) {
    return false;
  }
  s_exiting = true;
  s_exit_deleted = deleted;
  main_sync_exit_begin();
  window_set_click_config_provider(window, prv_ignore_click_config);
  s_exit_timer = app_timer_register(PLUGIN_SYNC_EXIT_WAIT_MS, prv_exit_timeout, NULL);
  prv_cancel_retry();
  prv_send();
  main_force_redraw();
  return true;
}

bool plugin_sync_is_exiting(void) {
  return s_exiting;
}

const char *plugin_sync_exit_message(void) {
  return (s_exiting && s_exit_deleted) ? "Deleted" : NULL;
}

#endif  // SETTINGS_SYNC_FEATURE
