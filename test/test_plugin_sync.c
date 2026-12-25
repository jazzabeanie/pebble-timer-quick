// Tests for plugin_sync.c: what value is sent, when, and how an exit waits.
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <cmocka.h>

#include "pebble.h"
#include "utility.h"
#include "timer.h"

// --- Clock, persistence, connection ---
static uint64_t s_now;
uint64_t epoch(void) { return s_now; }
void test_log_state(const char *event) {}

#define STORE_SIZE 16
static struct { bool used; uint32_t key; int32_t value; } s_store[STORE_SIZE];
static int prv_find(uint32_t key, bool create) {
  for (int i = 0; i < STORE_SIZE; i++) {
    if (s_store[i].used && s_store[i].key == key) return i;
  }
  for (int i = 0; create && i < STORE_SIZE; i++) {
    if (!s_store[i].used) {
      s_store[i].used = true;
      s_store[i].key = key;
      return i;
    }
  }
  return -1;
}
int32_t persist_read_int(const uint32_t key) {
  int i = prv_find(key, false);
  return i < 0 ? 0 : s_store[i].value;
}
status_t persist_write_int(const uint32_t key, const int32_t value) {
  s_store[prv_find(key, true)].value = value;
  return 0;
}
bool persist_exists(const uint32_t key) { return prv_find(key, false) >= 0; }
status_t persist_delete(const uint32_t key) {
  int i = prv_find(key, false);
  if (i >= 0) s_store[i].used = false;
  return 0;
}
int persist_write_data(const uint32_t key, const void *data, const size_t size) { return (int)size; }
int persist_read_data(const uint32_t key, void *buffer, const size_t size) { return 0; }
void vibes_long_pulse(void) {}
void vibes_cancel(void) {}
void vibes_enqueue_custom_pattern(VibePattern pattern) {}

static bool s_connected;
bool connection_service_peek_pebble_app_connection(void) { return s_connected; }

// --- App timers ---
#define TIMER_COUNT 8
static struct { bool active; uint64_t due; AppTimerCallback callback; void *data; } s_timers[TIMER_COUNT];
AppTimer *app_timer_register(uint32_t ms, AppTimerCallback callback, void *data) {
  for (int i = 0; i < TIMER_COUNT; i++) {
    if (!s_timers[i].active) {
      s_timers[i].active = true;
      s_timers[i].due = s_now + ms;
      s_timers[i].callback = callback;
      s_timers[i].data = data;
      return (AppTimer *)&s_timers[i];
    }
  }
  fail_msg("no free app timer");
  return NULL;
}
void app_timer_cancel(AppTimer *timer) { *(bool *)timer = false; }
static void prv_wait(uint64_t ms) {
  uint64_t target = s_now + ms;
  for (;;) {
    int next = -1;
    for (int i = 0; i < TIMER_COUNT; i++) {
      if (s_timers[i].active && s_timers[i].due <= target &&
          (next < 0 || s_timers[i].due < s_timers[next].due)) {
        next = i;
      }
    }
    if (next < 0) break;
    s_timers[next].active = false;
    s_now = s_timers[next].due;
    s_timers[next].callback(s_timers[next].data);
  }
  s_now = target;
}

// --- AppMessage ---
struct DictionaryIterator { uint32_t key; uint32_t value; };
struct Tuple { int unused; };
static struct DictionaryIterator s_outbox;
static AppMessageOutboxSent s_sent_callback;
static int s_send_count;
static bool s_outbox_busy;
AppMessageResult app_message_outbox_begin(DictionaryIterator **iterator) {
  if (s_outbox_busy) return APP_MSG_BUSY;
  s_outbox = (struct DictionaryIterator){0};
  *iterator = &s_outbox;
  return APP_MSG_OK;
}
int dict_write_uint32(DictionaryIterator *iter, const uint32_t key, const uint32_t value) {
  iter->key = key;
  iter->value = value;
  return 0;
}
AppMessageResult app_message_outbox_send(void) {
  s_send_count++;
  return APP_MSG_OK;
}
AppMessageOutboxSent app_message_register_outbox_sent(AppMessageOutboxSent callback) {
  s_sent_callback = callback;
  return NULL;
}
Tuple *dict_find(const DictionaryIterator *iter, const uint32_t key) {
  static struct Tuple tuple;
  return iter->key == key ? &tuple : NULL;
}

// --- Windows and the app ---
static ClickHandler s_clicks[NUM_BUTTONS];
void window_single_click_subscribe(ButtonId button, ClickHandler handler) { s_clicks[button] = handler; }
void window_set_click_config_provider(Window *window, ClickConfigProvider provider) { provider(window); }
static int s_pop_all_count;
void window_stack_pop_all(const bool animated) { s_pop_all_count++; }

#include "main.h"
#include "timer_list.h"
static ControlMode s_mode;
static bool s_list_on_top;
static bool s_alarm_at_done;
static int s_begin_count;
ControlMode main_get_control_mode(void) { return s_mode; }
bool timer_list_is_on_top(void) { return s_list_on_top; }
void main_sync_exit_begin(void) { s_begin_count++; }
bool main_sync_exit_done(void) { return s_alarm_at_done; }
void main_force_redraw(void) {}

#include "../src/plugin_sync.c"

#define KEY 18
#define T0_MS 1000000000ULL
#define T0_S (T0_MS / 1000)

// A launch: the module statics start again, the persisted data stays
static void prv_launch(void) {
  memset(s_timers, 0, sizeof(s_timers));
  memset(s_clicks, 0, sizeof(s_clicks));
  s_ready = s_in_flight = s_exiting = s_exit_deleted = false;
  s_failures = 0;
  s_retry_timer = s_exit_timer = NULL;
  s_send_count = s_pop_all_count = s_begin_count = 0;
  s_outbox_busy = false;
  plugin_sync_init();
}

static int setup(void **state) {
  s_now = T0_MS;
  memset(s_store, 0, sizeof(s_store));
  s_connected = true;
  s_mode = ControlModeCounting;
  s_list_on_top = false;
  s_alarm_at_done = false;
  timer_count = 0;
  timer_set_active_slot(0);
  prv_launch();
  return 0;
}

static void prv_countdown(uint8_t slot, int64_t length_ms, int64_t elapsed_ms) {
  timer_slots[slot] = (Timer){.length_ms = length_ms, .start_ms = (int64_t)s_now - elapsed_ms,
                              .can_vibrate = true};
  if (slot >= timer_count) timer_count = slot + 1;
}

// The phone acknowledges the message in the outbox
static void prv_ack(void) { s_sent_callback(&s_outbox, NULL); }
static void prv_nack(void) { plugin_sync_outbox_failed(&s_outbox, APP_MSG_SEND_TIMEOUT); }

// --- The value ---
static void test_value_is_earliest_running_countdown(void **state) {
  prv_countdown(0, 600000, 0);
  prv_countdown(1, 300000, 1000);
  prv_countdown(2, 60000, 0);
  timer_slots[2].is_paused = true;
  timer_slots[2].start_ms = 0;
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 1);
  assert_int_equal(s_outbox.key, KEY);
  assert_int_equal(s_outbox.value, T0_S + 299);
}

static void test_value_ignores_stopwatch_and_ended(void **state) {
  prv_countdown(0, 0, 5000);      // stopwatch
  prv_countdown(1, 1000, 5000);   // ended
  persist_write_int(PERSIST_CONFIRMED_END_KEY, T0_S + 100);
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 1);
  assert_int_equal(s_outbox.value, 0);
}

// --- When to send ---
static void test_no_send_before_js_is_ready(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_update();
  assert_int_equal(s_send_count, 0);
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 1);
}

static void test_no_send_of_confirmed_value(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  prv_ack();
  s_now += 5000;
  plugin_sync_update();
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 1);
}

static void test_no_send_of_none_when_nothing_was_sent(void **state) {
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 0);
}

static void test_no_send_of_none_after_the_end_passed(void **state) {
  persist_write_int(PERSIST_CONFIRMED_END_KEY, T0_S - 10);
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 0);
}

static void test_pause_sends_none(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  prv_ack();
  timer_toggle_play_pause();
  plugin_sync_update();
  assert_int_equal(s_send_count, 2);
  assert_int_equal(s_outbox.value, 0);
}

static void test_one_message_in_flight(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  prv_countdown(1, 300000, 0);
  plugin_sync_update();
  assert_int_equal(s_send_count, 1);
  prv_ack();
  assert_int_equal(s_send_count, 2);
  assert_int_equal(s_outbox.value, T0_S + 300);
}

static void test_edit_is_not_sent_until_it_ends(void **state) {
  s_mode = ControlModeNew;
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 0);
  s_mode = ControlModeCounting;
  plugin_sync_update();
  assert_int_equal(s_send_count, 1);
}

static void test_list_sends_whatever_the_mode(void **state) {
  s_mode = ControlModeNew;
  s_list_on_top = true;
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 1);
}

static void test_busy_outbox_is_tried_again(void **state) {
  prv_countdown(0, 600000, 0);
  s_outbox_busy = true;
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 0);
  s_outbox_busy = false;
  prv_wait(200);
  assert_int_equal(s_send_count, 1);
}

static void test_failed_send_is_retried_three_times(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  for (int i = 0; i < 10; i++) {
    if (s_in_flight) prv_nack();
    prv_wait(1000);
    plugin_sync_update();
  }
  assert_int_equal(s_send_count, 4);
  // A new value starts again
  prv_countdown(1, 300000, 0);
  plugin_sync_update();
  assert_int_equal(s_send_count, 5);
}

static void test_other_messages_are_ignored(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  struct DictionaryIterator settings_request = {.key = 11};
  plugin_sync_outbox_failed(&settings_request, APP_MSG_NOT_CONNECTED);
  s_sent_callback(&settings_request, NULL);
  assert_true(s_in_flight);
}

// --- Needs sync ---
static void test_needs_sync_until_ack(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_int_equal(persist_read_int(PERSIST_NEEDS_SYNC_KEY), 1);
  prv_ack();
  assert_false(persist_exists(PERSIST_NEEDS_SYNC_KEY));
  assert_int_equal(persist_read_int(PERSIST_CONFIRMED_END_KEY), T0_S + 600);
}

static void test_next_launch_sends_after_no_ack(void **state) {
  prv_countdown(0, 600000, 0);
  persist_write_int(PERSIST_CONFIRMED_END_KEY, T0_S + 600);
  persist_write_int(PERSIST_NEEDS_SYNC_KEY, 1);
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 1);
}

// --- Exit ---
static void test_exit_disconnected_closes_at_once(void **state) {
  prv_countdown(0, 600000, 0);
  s_connected = false;
  assert_false(plugin_sync_exit(NULL, false));
  assert_int_equal(s_begin_count, 0);
}

static void test_exit_unchanged_closes_at_once(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  prv_ack();
  assert_false(plugin_sync_exit(NULL, false));
}

static void test_exit_waits_for_ack(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_true(plugin_sync_exit(NULL, false));
  assert_true(plugin_sync_is_exiting());
  assert_int_equal(s_begin_count, 1);
  assert_int_equal(s_pop_all_count, 0);
  prv_ack();
  assert_int_equal(s_pop_all_count, 1);
}

static void test_exit_sends_the_new_value_after_an_older_one(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  prv_countdown(1, 300000, 0);
  assert_true(plugin_sync_exit(NULL, false));
  prv_ack();
  assert_int_equal(s_pop_all_count, 0);
  assert_int_equal(s_outbox.value, T0_S + 300);
  prv_ack();
  assert_int_equal(s_pop_all_count, 1);
}

static void test_exit_times_out(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_true(plugin_sync_exit(NULL, false));
  prv_wait(PLUGIN_SYNC_EXIT_WAIT_MS - 1);
  assert_int_equal(s_pop_all_count, 0);
  prv_wait(1);
  assert_int_equal(s_pop_all_count, 1);
  assert_int_equal(persist_read_int(PERSIST_NEEDS_SYNC_KEY), 1);
}

static void test_exit_waits_for_js_to_be_ready(void **state) {
  prv_countdown(0, 600000, 0);
  assert_true(plugin_sync_exit(NULL, false));
  assert_int_equal(s_send_count, 0);
  plugin_sync_js_ready();
  assert_int_equal(s_send_count, 1);
  prv_ack();
  assert_int_equal(s_pop_all_count, 1);
}

static void test_exit_retries_a_failed_send(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_true(plugin_sync_exit(NULL, false));
  prv_nack();
  prv_wait(200);
  assert_int_equal(s_send_count, 2);
  prv_ack();
  assert_int_equal(s_pop_all_count, 1);
}

// The watch can report a connection for a while after the phone has gone
static void test_exit_closes_when_the_send_finds_no_phone(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_true(plugin_sync_exit(NULL, true));
  plugin_sync_outbox_failed(&s_outbox, APP_MSG_NOT_CONNECTED);
  assert_int_equal(s_pop_all_count, 1);
  assert_false(plugin_sync_is_exiting());
  prv_wait(2000);
  assert_int_equal(s_send_count, 1);
  assert_int_equal(s_pop_all_count, 1);
}

static void test_exit_ignores_all_buttons(void **state) {
  prv_countdown(0, 600000, 0);
  assert_true(plugin_sync_exit(NULL, false));
  for (int button = 0; button < NUM_BUTTONS; button++) {
    assert_non_null(s_clicks[button]);
    s_clicks[button](NULL, NULL);
  }
  assert_int_equal(s_pop_all_count, 0);
  // A second exit (the list's idle timer, the quit timer) changes nothing
  assert_true(plugin_sync_exit(NULL, false));
  assert_int_equal(s_begin_count, 1);
}

static void test_exit_stays_open_for_an_alarm(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_true(plugin_sync_exit(NULL, false));
  s_alarm_at_done = true;
  prv_ack();
  assert_int_equal(s_pop_all_count, 0);
  assert_false(plugin_sync_is_exiting());
}

static void test_exit_message_only_after_delete(void **state) {
  prv_countdown(0, 600000, 0);
  plugin_sync_js_ready();
  assert_true(plugin_sync_exit(NULL, false));
  assert_null(plugin_sync_exit_message());
  prv_launch();
  plugin_sync_js_ready();
  assert_true(plugin_sync_exit(NULL, true));
  assert_string_equal(plugin_sync_exit_message(), "Deleted");
}

int main(void) {
  const struct CMUnitTest tests[] = {
    cmocka_unit_test_setup(test_value_is_earliest_running_countdown, setup),
    cmocka_unit_test_setup(test_value_ignores_stopwatch_and_ended, setup),
    cmocka_unit_test_setup(test_no_send_before_js_is_ready, setup),
    cmocka_unit_test_setup(test_no_send_of_confirmed_value, setup),
    cmocka_unit_test_setup(test_no_send_of_none_when_nothing_was_sent, setup),
    cmocka_unit_test_setup(test_no_send_of_none_after_the_end_passed, setup),
    cmocka_unit_test_setup(test_pause_sends_none, setup),
    cmocka_unit_test_setup(test_one_message_in_flight, setup),
    cmocka_unit_test_setup(test_edit_is_not_sent_until_it_ends, setup),
    cmocka_unit_test_setup(test_list_sends_whatever_the_mode, setup),
    cmocka_unit_test_setup(test_busy_outbox_is_tried_again, setup),
    cmocka_unit_test_setup(test_failed_send_is_retried_three_times, setup),
    cmocka_unit_test_setup(test_other_messages_are_ignored, setup),
    cmocka_unit_test_setup(test_needs_sync_until_ack, setup),
    cmocka_unit_test_setup(test_next_launch_sends_after_no_ack, setup),
    cmocka_unit_test_setup(test_exit_disconnected_closes_at_once, setup),
    cmocka_unit_test_setup(test_exit_unchanged_closes_at_once, setup),
    cmocka_unit_test_setup(test_exit_waits_for_ack, setup),
    cmocka_unit_test_setup(test_exit_sends_the_new_value_after_an_older_one, setup),
    cmocka_unit_test_setup(test_exit_times_out, setup),
    cmocka_unit_test_setup(test_exit_waits_for_js_to_be_ready, setup),
    cmocka_unit_test_setup(test_exit_retries_a_failed_send, setup),
    cmocka_unit_test_setup(test_exit_closes_when_the_send_finds_no_phone, setup),
    cmocka_unit_test_setup(test_exit_ignores_all_buttons, setup),
    cmocka_unit_test_setup(test_exit_stays_open_for_an_alarm, setup),
    cmocka_unit_test_setup(test_exit_message_only_after_delete, setup),
  };
  return cmocka_run_group_tests(tests, NULL, NULL);
}
