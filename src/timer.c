// @file timer.c
// @brief Data and controls for timer
//
// Contains data and all functions for setting and accessing
// a timer. Also saves and loads timers between closing and reopening.
//
// @author Eric D. Phillips & Jared Johnston
// @date October 26, 2015
// @bugs No known bugs

#include "timer.h"
#include "utility.h"
#include "mnemonic.h"
#include <time.h>

#define PERSIST_VERSION 9
#define PERSIST_VERSION_KEY 4342896
// Legacy keys kept for cleanup only
#define PERSIST_TIMER_KEY_V2_DATA 58734
#define PERSIST_TIMER_KEY         58736
#define PERSIST_TIMER_KEY_V1_LEGACY 3456

// Multi-timer persistence
#define PERSIST_TIMER_COUNT_KEY     59000
#define PERSIST_TIMER_SLOTS_BASE    59001
#define PERSIST_TIMER_SLOT_KEY(n)   (PERSIST_TIMER_SLOTS_BASE + (n))
// The highest slot count that any platform or version saves. A saved count
// above it is bad data.
#define PERSIST_MAX_SAVED_TIMERS    32

#define VIBRATION_LENGTH_MS 30000

// Vibration sequence
static const uint32_t vibe_sequence[] = {150, 200, 300};
static const VibePattern vibe_pattern = {
  .durations = vibe_sequence,
  .num_segments = ARRAY_LENGTH(vibe_sequence),
};

// Multi-timer globals
Timer timer_slots[MAX_TIMERS];
uint8_t timer_count = 0;
static uint8_t s_active_slot = 0;

// Alarm watch state (not saved; see timer.h). The masks hold one bit per slot.
_Static_assert(MAX_TIMERS <= 32, "slot masks are uint32_t");
static uint32_t s_watch_mask = 0;
// The slot whose alarm was shown late, and its overtime when it was shown
static int8_t s_alarm_shown_slot = -1;
static int64_t s_alarm_shown_ms = 0;
// The slot whose alarm has vibrated since it last ended
static int8_t s_alarm_rang_slot = -1;

// Forget the "alarm shown" and "alarm rang" values of the active slot: its
// countdown starts again, so its next alarm is a new one
static void prv_alarm_state_clear(void) {
  if (s_alarm_shown_slot == (int8_t)s_active_slot) {
    s_alarm_shown_slot = -1;
  }
  if (s_alarm_rang_slot == (int8_t)s_active_slot) {
    s_alarm_rang_slot = -1;
  }
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Active Slot Helpers
//

uint8_t timer_get_active_slot(void) {
  return s_active_slot;
}

void timer_set_active_slot(uint8_t index) {
  s_active_slot = index;
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// API Functions
//

// Get the displayed (split) value divided into time parts. The split equals
// the timer value whenever no lap has been recorded, so this is unchanged for
// countdown timers and un-lapped stopwatches.
void timer_get_time_parts(uint16_t *hr, uint16_t *min, uint16_t *sec) {
  int64_t value = timer_get_split_ms();
  (*hr) = value / MSEC_IN_HR;
  (*min) = value % MSEC_IN_HR / MSEC_IN_MIN;
  (*sec) = value % MSEC_IN_MIN / MSEC_IN_SEC;
}

// Get the millisecond component (0-999) of the displayed (split) value
uint16_t timer_get_ms_part(void) {
  return (uint16_t)(timer_get_split_ms() % MSEC_IN_SEC);
}

// Get the timer time in milliseconds assuming the following conditions
// 1. when the timer is running, start_ms represents the epoch when it was started
// 2. when it is paused, start_ms represents the time is has been running (elapsed)
int64_t timer_get_value_ms(void) {
  // Calculate elapsed time based on timer state
  int64_t elapsed;
  if (!timer_data.is_paused) {
    // Running timer: elapsed = current time - start time
    // Note: elapsed can be negative if start_ms is in the future
    elapsed = epoch() - timer_data.start_ms;
  } else {
    // Paused timer: start_ms stores the elapsed time
    elapsed = timer_data.start_ms;
  }

  // Calculate raw value: positive = countdown time remaining, negative = chrono time elapsed
  int64_t raw_value = timer_data.length_ms - elapsed;

  // Return absolute value
  if (raw_value < 0) {
    return -raw_value;
  }
  return raw_value;
}

// Get the current split in milliseconds: value since the most recent lap.
// last_lap_ms is 0 unless a lap has been recorded, so this equals the timer
// value for every timer without laps.
int64_t timer_get_split_ms(void) {
#if LAP_FEATURE
  return timer_get_value_ms() - timer_data.last_lap_ms;
#else
  return timer_get_value_ms();
#endif
}

// Get the total timer time in milliseconds
int64_t timer_get_length_ms(void) {
  return timer_data.length_ms;
}

// Check if the timer is vibrating
bool timer_is_vibrating(void) {
  return timer_is_chrono() && !timer_data.is_paused && timer_data.can_vibrate;
}

// Check if timer is in stopwatch mode
bool timer_is_chrono(void) {
  // Calculate elapsed time based on timer state
  int64_t elapsed_ms;
  if (!timer_data.is_paused) {
    // Running timer: elapsed = current time - start time
    // Note: elapsed can be negative if start_ms is in the future
    elapsed_ms = epoch() - timer_data.start_ms;
  } else {
    // Paused timer: start_ms stores the elapsed time
    elapsed_ms = timer_data.start_ms;
  }

  // Chrono mode when elapsed time exceeds length (raw_value <= 0)
  return timer_data.length_ms - elapsed_ms <= 0;
}

// Check if timer or stopwatch is paused
bool timer_is_paused(void) {
  return timer_data.is_paused;
}

// Check if the timer is elapsed and vibrate if this is the first call after elapsing
void timer_check_elapsed(void) {
  if (timer_is_chrono() && !timer_is_paused() && timer_data.can_vibrate) {
    timer_data.elapsed = true;
    if (timer_data.is_repeating && timer_data.repeat_count > 1) {
      timer_data.repeat_count--;
      timer_repeat_restart();
      vibes_long_pulse(); // Vibrate briefly on repeat
      test_log_state("timer_repeat");
      return;
    }
    // stop vibration after certain duration, counted from when the alarm was
    // shown if it was shown late (a held alarm vibrates for its full time)
    int64_t overtime = timer_get_value_ms();
    if (s_alarm_shown_slot == (int8_t)s_active_slot) {
      overtime -= s_alarm_shown_ms;
    }
    if (overtime > VIBRATION_LENGTH_MS) {
      timer_data.can_vibrate = false;
      if (timer_data.auto_snooze_count < 5) {
        timer_data.auto_snooze_count++;
        timer_increment(SNOOZE_INCREMENT_MS);
      }
    } else {
      // vibrate
      vibes_enqueue_custom_pattern(vibe_pattern);
      s_alarm_rang_slot = s_active_slot;
    }
  }
}

// Restart the current cycle at the base length, deducting the overshoot past
// the alarm so repeated cycles stay aligned with the original schedule
void timer_repeat_restart(void) {
  int64_t now = 0;
  int64_t elapsed;
  if (!timer_data.is_paused) {
    now = epoch();
    elapsed = now - timer_data.start_ms;
  } else {
    elapsed = timer_data.start_ms;
  }
  int64_t overshoot = elapsed - timer_data.length_ms;
  if (overshoot < 0) {
    overshoot = 0;
  }
  timer_data.length_ms = timer_data.base_length_ms;
  if (!timer_data.is_paused) {
    timer_data.start_ms = now - overshoot;
  } else {
    timer_data.start_ms = overshoot;
  }
  // enable vibration
  if (timer_data.length_ms > 0) {
    timer_data.can_vibrate = true;
  }
  timer_data.elapsed = false;
  prv_alarm_state_clear();
}

// Increment timer value currently being edited
void timer_increment(int64_t increment) {
  prv_alarm_state_clear();
  timer_data.length_ms += increment;
  // Read the clock once: raw > 0 is a countdown, raw <= 0 a stopwatch
  int64_t elapsed = timer_data.is_paused ? timer_data.start_ms
                                         : (int64_t)epoch() - timer_data.start_ms;
  int64_t raw = timer_data.length_ms - elapsed;
  if (raw < MSEC_IN_SEC && raw > -MSEC_IN_SEC) {
    // if at zero, remove any leftover milliseconds
    timer_reset();
  } else if (timer_data.length_ms > 0 && raw > 0) {
    // enable vibration, but only for a countdown: a running stopwatch can still
    // be past the new length (time added in EditSec is less than the time it
    // has run), and arming it would start a false alarm at the next refresh
    timer_data.can_vibrate = true;
  }
  timer_data.elapsed = false;
}

// Increment stopwatch (chrono) value currently being edited by adjusting start time
void timer_increment_chrono(int64_t increment) {
  // adjust start time or elapsed time effectively add time to the stopwatch
  if (!timer_data.is_paused) {
    timer_data.start_ms -= increment;
  } else {
    timer_data.start_ms += increment;
  }
  timer_data.elapsed = false;
}

// Toggle play pause state for timer
void timer_toggle_play_pause(void) {
  if (!timer_data.is_paused) {
    // Pause: store elapsed time in start_ms
    timer_data.start_ms = epoch() - timer_data.start_ms;
    timer_data.is_paused = true;
  } else {
    // Resume: store start epoch in start_ms
    timer_data.start_ms = epoch() - timer_data.start_ms;
    timer_data.is_paused = false;
  }
}

#if LAP_FEATURE
// Pause the running active timer as if it was paused at at_ms
void timer_pause_at(int64_t at_ms) {
  if (timer_data.is_paused) {
    return;
  }
  // Pause: store elapsed time in start_ms
  timer_data.start_ms = at_ms - timer_data.start_ms;
  timer_data.is_paused = true;
}
#endif

//! Rewind the timer back to its original value
void timer_rewind(void) {
  timer_data.start_ms = 0;
#if LAP_FEATURE
  timer_data.last_lap_ms = 0;
#endif
  timer_data.is_paused = true;
  // enable vibration
  if (timer_data.length_ms) {
    timer_data.can_vibrate = true;
  }
  timer_data.elapsed = false;
}

// Restart the timer from its original value
void timer_restart(void) {
  if (timer_data.base_length_ms > 0) {
      // Countdown: restore to base length
      timer_data.length_ms = timer_data.base_length_ms;
  } else {
      // Chrono: reset to 0
      timer_data.length_ms = 0;
  }

  if (timer_data.is_paused) {
      // If paused, reset elapsed time to 0
      timer_data.start_ms = 0;
  } else {
      // If running, restart running from now
      timer_data.start_ms = epoch();
  }

  // enable vibration if length > 0
  if (timer_data.length_ms > 0) {
    timer_data.can_vibrate = true;
  } else {
    timer_data.can_vibrate = false;
  }

  // Restore repeat count from base
  if (timer_data.is_repeating) {
    timer_data.repeat_count = timer_data.base_repeat_count;
  }

#if LAP_FEATURE
  // The split restarts with the timer (lap numbering is reset separately, only
  // when the Lap Stopwatch feature handles the restart)
  timer_data.last_lap_ms = 0;
#endif

  timer_data.auto_snooze_count = 0;
  timer_data.elapsed = false;
  prv_alarm_state_clear();
}

// Reset the timer to zero
void timer_reset(void) {
  prv_alarm_state_clear();
  timer_data.length_ms = 0;
  timer_data.base_length_ms = 0;
  timer_data.start_ms = 0;
#if LAP_FEATURE
  timer_data.last_lap_ms = 0;
  timer_data.lap_count = 0;
#endif
  timer_data.is_paused = true;
  // disable vibration
  timer_data.can_vibrate = false;
  timer_data.auto_snooze_count = 0;
  timer_data.is_repeating = false;
  timer_data.repeat_count = 0;
  timer_data.base_repeat_count = 0;
  timer_data.elapsed = false;
}

// Save all timer slots to persistent storage
void timer_persist_store(void) {
  persist_write_int(PERSIST_VERSION_KEY, PERSIST_VERSION);
  persist_write_int(PERSIST_TIMER_COUNT_KEY, (int32_t)timer_count);
  for (uint8_t i = 0; i < timer_count; i++) {
    persist_write_data(PERSIST_TIMER_SLOT_KEY(i), &timer_slots[i], sizeof(Timer));
  }
  // Clean up legacy single-timer keys
  if (persist_exists(PERSIST_TIMER_KEY)) {
    persist_delete(PERSIST_TIMER_KEY);
  }
  if (persist_exists(PERSIST_TIMER_KEY_V2_DATA)) {
    persist_delete(PERSIST_TIMER_KEY_V2_DATA);
  }
  if (persist_exists(PERSIST_TIMER_KEY_V1_LEGACY)) {
    persist_delete(PERSIST_TIMER_KEY_V1_LEGACY);
  }
}

// Reset the auto snooze count
void timer_reset_auto_snooze(void) {
  timer_data.auto_snooze_count = 0;
}

// Read all timer slots from persistent storage
void timer_persist_read(void) {
  int version = persist_read_int(PERSIST_VERSION_KEY);
  if (version < PERSIST_VERSION) {
    TEST_LOG(APP_LOG_LEVEL_INFO, "Old version (%d), resetting data.", version);
    timer_count = 0;
    s_active_slot = 0;
    timer_reset();
    return;
  }

  if (!persist_exists(PERSIST_TIMER_COUNT_KEY)) {
    timer_count = 0;
    s_active_slot = 0;
    timer_reset();
    return;
  }

  int32_t count = persist_read_int(PERSIST_TIMER_COUNT_KEY);
  if (count < 0 || count > PERSIST_MAX_SAVED_TIMERS) {
    timer_count = 0;
    s_active_slot = 0;
    timer_reset();
    return;
  }
  // More saved slots than the limit (saved by a version with a higher limit):
  // keep the first MAX_TIMERS slots, which keep their slot numbers, and remove
  // the saved data of the others
  while (count > MAX_TIMERS) {
    count--;
    persist_delete(PERSIST_TIMER_SLOT_KEY(count));
  }

  timer_count = (uint8_t)count;
  if (timer_count == 0) {
    timer_reset();
  }
  for (uint8_t i = 0; i < timer_count; i++) {
    if (persist_exists(PERSIST_TIMER_SLOT_KEY(i))) {
      persist_read_data(PERSIST_TIMER_SLOT_KEY(i), &timer_slots[i], sizeof(Timer));
    } else {
      // Initialize missing slot as reset timer
      timer_slots[i] = (Timer){0};
      timer_slots[i].is_paused = true;
    }
  }
  s_active_slot = 0;
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Multi-Timer Management
//

void timer_assign_name(uint8_t new_idx) {
#if LAP_FEATURE
  // An auto-assigned mnemonic replaces any prior name; the slot is no longer
  // considered user-renamed (so a later restart may reassign again).
  timer_slots[new_idx].has_custom_name = false;
#endif
#if !MNEMONIC_FEATURE
  // "Timer N": N is the lowest number from 1 that no other slot's name uses.
  // The number is one digit: the other slots can use MAX_TIMERS - 1 numbers.
  _Static_assert(MAX_TIMERS <= 9, "the Timer N name has one digit");
  char *name = timer_slots[new_idx].name;
  memcpy(name, "Timer 0", 8);
  bool collision;
  do {
    name[6]++;
    collision = false;
    for (uint8_t i = 0; i < timer_count; i++) {
      if (i != new_idx && strcmp(timer_slots[i].name, name) == 0) {
        collision = true;
      }
    }
  } while (collision);
#else
  time_t t = (time_t)(timer_slots[new_idx].start_ms / 1000);
  struct tm *tm_info = localtime(&t);
  const char *adj, *noun;
  mnemonic_generate_name(tm_info->tm_hour, tm_info->tm_min, &adj, &noun);

  // Max base: "awesome honeybee" = 16 chars; fits in 17-byte buffer.
  char base[17];
  snprintf(base, sizeof(base), "%s %s", adj, noun);

  int suffix = 1;
  bool collision;
  do {
    collision = false;
    if (suffix == 1) {
      snprintf(timer_slots[new_idx].name, sizeof(timer_slots[new_idx].name), "%s", base);
    } else {
      // suffix can exceed a single digit with MAX_TIMERS slots
      snprintf(timer_slots[new_idx].name, sizeof(timer_slots[new_idx].name),
               "%s %d", base, suffix);
    }
    // Compare against every other slot (not just lower indices) so reassigning
    // a name to an existing slot also avoids collisions with later slots.
    for (uint8_t i = 0; i < timer_count; i++) {
      if (i == new_idx) {
        continue;
      }
      if (strncmp(timer_slots[i].name, timer_slots[new_idx].name,
                  sizeof(timer_slots[new_idx].name)) == 0) {
        collision = true;
        break;
      }
    }
    suffix++;
  } while (collision);
#endif  // MNEMONIC_FEATURE
}

// Returns true if c is an ASCII alphanumeric character
static bool prv_is_alnum(char c) {
  return (c >= '0' && c <= '9') ||
         (c >= 'a' && c <= 'z') ||
         (c >= 'A' && c <= 'Z');
}

// Set a user-provided name on a slot, trimming leading/trailing non-alphanumeric
// characters (whitespace, punctuation, symbols) and truncating to fit
void timer_set_name(uint8_t idx, const char *name) {
  if (idx >= MAX_TIMERS || name == NULL) {
    return;
  }
  // Max usable characters (buffer size minus the null terminator)
  const size_t max_chars = sizeof(timer_slots[idx].name) - 1;

  // Trim leading non-alphanumeric characters (whitespace, punctuation, symbols)
  const char *start = name;
  while (*start != '\0' && !prv_is_alnum(*start)) {
    start++;
  }
  // Trim trailing non-alphanumeric characters
  const char *end = start;
  while (*end != '\0') {
    end++;
  }
  while (end > start && !prv_is_alnum(end[-1])) {
    end--;
  }

  size_t len = (size_t)(end - start);
  if (len > max_chars) {
    // Truncate at the last word boundary that keeps the text within max_chars.
    size_t cut = 0;
    for (size_t i = 0; i < len && i <= max_chars; i++) {
      if (start[i] == ' ') {
        cut = i;
      }
    }
    // cut == 0 means a single token longer than the field: hard-truncate.
    len = (cut > 0) ? cut : max_chars;
  }

  char *dst = timer_slots[idx].name;
  for (size_t i = 0; i < len; i++) {
    dst[i] = start[i];
  }
  dst[len] = '\0';

#if LAP_FEATURE
  // Mark the slot as user-renamed so a stopwatch restart preserves this name
  // rather than reassigning a fresh mnemonic.
  timer_slots[idx].has_custom_name = true;
#endif

  timer_persist_store();
}

// Allocate next free slot as a running stopwatch; returns slot index or -1 if full
int8_t timer_slot_create(void) {
  if (timer_count >= MAX_TIMERS) return -1;
  uint8_t idx = timer_count;
  timer_count++;
  timer_slots[idx] = (Timer){
    .length_ms        = 0,
    .start_ms         = epoch(),
    .base_length_ms   = 0,
    .elapsed          = false,
    .can_vibrate      = false,
    .reset_on_init    = false,
    .auto_snooze_count = 0,
    .is_repeating     = false,
    .repeat_count     = 0,
    .base_repeat_count = 0,
    .is_paused        = false,
  };
  timer_assign_name(idx);
  return (int8_t)idx;
}

// Remove the bit of a deleted slot from a slot mask and move the higher bits down
uint32_t timer_mask_delete_bit(uint32_t mask, uint8_t index) {
  uint32_t low = (1u << index) - 1;
  return (mask & low) | ((mask >> 1) & ~low);
}

// Where a slot number points after the slot at index is deleted (-1 if it was
// the deleted slot)
static int8_t prv_slot_after_delete(int8_t slot, uint8_t index) {
  if (slot == (int8_t)index) {
    return -1;
  }
  return (slot > (int8_t)index) ? slot - 1 : slot;
}

// Delete the slot at index, compact the array, and clear the freed persist key
void timer_slot_delete(uint8_t index) {
  if (index >= timer_count) return;
  // Compact: shift remaining slots down
  for (uint8_t i = index; i < timer_count - 1; i++) {
    timer_slots[i] = timer_slots[i + 1];
  }
  timer_count--;
  // Clear the now-unused last persist slot
  uint32_t freed_key = PERSIST_TIMER_SLOT_KEY(timer_count);
  if (persist_exists(freed_key)) {
    persist_delete(freed_key);
  }
  // Adjust active slot index
  if (timer_count == 0) {
    s_active_slot = 0;
  } else if (s_active_slot >= timer_count) {
    s_active_slot = timer_count - 1;
  } else if (s_active_slot > index) {
    s_active_slot--;
  }
  // Keep the alarm watch state in step with the slots that moved down
  s_watch_mask = timer_mask_delete_bit(s_watch_mask, index);
  s_alarm_shown_slot = prv_slot_after_delete(s_alarm_shown_slot, index);
  s_alarm_rang_slot = prv_slot_after_delete(s_alarm_rang_slot, index);
}

// Helper: get elapsed ms for a slot (works for paused and running)
static int64_t prv_slot_elapsed_ms(const Timer *t) {
  if (t->is_paused) {
    return t->start_ms;
  }
  return epoch() - t->start_ms;
}

// Helper: returns true if a slot is in chrono (stopwatch) mode
static bool prv_slot_is_chrono(const Timer *t) {
  return t->length_ms - prv_slot_elapsed_ms(t) <= 0;
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Alarm Watch
//

// Scan the slots of a mask for running countdowns (length set, not paused)
// that have ended (ended == true) or that still have time left. Stores the
// slots it finds in *found (if not NULL), and returns the one with the least
// time left: the first that ended, or the next to end. Returns -1 for none.
static int8_t prv_scan_countdowns(uint32_t mask, bool ended, uint32_t *found) {
  int8_t best = -1;
  int64_t best_remaining = 0;
  uint32_t result = 0;
  for (uint8_t i = 0; i < timer_count; i++) {
    const Timer *t = &timer_slots[i];
    if (!(mask & (1u << i)) || t->is_paused || t->length_ms <= 0) {
      continue;
    }
    int64_t remaining = t->length_ms - prv_slot_elapsed_ms(t);
    // An ended countdown that can no longer vibrate (its alarm was silenced)
    // has no alarm left to show
    if ((remaining <= 0) != ended || (ended && !t->can_vibrate)) {
      continue;
    }
    result |= 1u << i;
    if (best < 0 || remaining < best_remaining) {
      best = (int8_t)i;
      best_remaining = remaining;
    }
  }
  if (found) {
    *found = result;
  }
  return best;
}

// Get the slots that are running countdowns with time left
uint32_t timer_running_countdown_mask(void) {
  uint32_t found;
  prv_scan_countdowns(UINT32_MAX, false, &found);
  return found;
}

// Get the slots of a mask whose countdown has reached zero
uint32_t timer_ended_mask(uint32_t mask) {
  uint32_t found;
  prv_scan_countdowns(mask, true, &found);
  return found;
}

// Find the slot of a mask whose countdown reached zero first
int8_t timer_find_ended_countdown(uint32_t mask) {
  return prv_scan_countdowns(mask, true, NULL);
}

// Find the slot of a mask that is a running countdown and ends soonest
int8_t timer_next_ending_slot(uint32_t mask) {
  return prv_scan_countdowns(mask, false, NULL);
}

// Get the time until the soonest end among the running countdowns of a mask
int64_t timer_next_watched_end_ms(uint32_t mask) {
  int8_t slot = prv_scan_countdowns(mask, false, NULL);
  if (slot < 0) {
    return -1;
  }
  return timer_slots[slot].length_ms - prv_slot_elapsed_ms(&timer_slots[slot]);
}

// Add every running countdown with time left to the watch mask
void timer_watch_add_running(void) {
  s_watch_mask |= timer_running_countdown_mask();
}

// Remove one slot from the watch mask
void timer_watch_clear(uint8_t slot) {
  s_watch_mask &= ~(1u << slot);
}

// Get the watch mask
uint32_t timer_watch_mask(void) {
  return s_watch_mask;
}

// Start the watch state at launch
void timer_watch_restore(uint32_t mask) {
  s_watch_mask = mask;
  s_alarm_shown_slot = -1;
  s_alarm_rang_slot = -1;
}

// Mark the active slot's alarm as shown now
void timer_alarm_mark_shown(void) {
  int64_t overtime = prv_slot_elapsed_ms(&timer_data) - timer_data.length_ms;
  s_alarm_shown_slot = s_active_slot;
  s_alarm_shown_ms = (overtime > 0) ? overtime : 0;
}

// Get the slot whose alarm was marked as shown
int8_t timer_alarm_shown_slot(void) {
  return s_alarm_shown_slot;
}

// Get the slot whose alarm has vibrated since it last ended
int8_t timer_alarm_rang_slot(void) {
  return s_alarm_rang_slot;
}

#if LAP_FEATURE
// Record a lap: copy the source into a free slot as a paused snapshot frozen at
// the source's value at at_ms, then advance the source's lap boundary
int8_t timer_slot_lap_at(uint8_t src_idx, int64_t at_ms) {
  if (src_idx >= timer_count || timer_count >= MAX_TIMERS) {
    return -1;
  }
  uint8_t idx = timer_count;
  timer_count++;
  Timer *src = &timer_slots[src_idx];
  int64_t snapshot_ms = src->is_paused ? src->start_ms : at_ms - src->start_ms;
  Timer *copy = &timer_slots[idx];
  *copy = *src;
  // Paused slot stores its elapsed time in start_ms, freezing the value at the
  // snapshot. last_lap_ms is carried from the source (the previous lap's
  // cumulative), so the copy displays this lap's split and cumulative.
  copy->is_paused = true;
  copy->start_ms = snapshot_ms;
  copy->can_vibrate = false;
  copy->elapsed = false;
  // "Lap [n]: <src name>": snprintf trims the END of the source name when the
  // prefix would overflow the buffer, keeping the prefix intact. Built in a
  // local buffer because source and destination both live in timer_slots.
  uint8_t n = src->lap_count + 1;
  char lap_name[sizeof(copy->name)];
  snprintf(lap_name, sizeof(lap_name), "Lap %u: %s", (unsigned)n, src->name);
  memcpy(copy->name, lap_name, sizeof(copy->name));
  // The source keeps running; its split restarts from this lap. The split
  // model only applies to stopwatches: a countdown source keeps last_lap_ms
  // at 0 so its displayed value (value - last_lap_ms) is unaffected.
  if (src->length_ms - snapshot_ms <= 0) {
    src->last_lap_ms = snapshot_ms;
  }
  src->lap_count = n;
  return (int8_t)idx;
}

// Record a lap at the source's current value
int8_t timer_slot_lap(uint8_t src_idx) {
  return timer_slot_lap_at(src_idx, epoch());
}
#endif  // LAP_FEATURE

// Fill out_indices with slot indices sorted by expiry
void timer_get_sorted_slots(uint8_t *out_indices, uint8_t *out_count) {
  uint8_t countdown[MAX_TIMERS];
  uint8_t countdown_count = 0;
  uint8_t chrono[MAX_TIMERS];
  uint8_t chrono_count = 0;

  for (uint8_t i = 0; i < timer_count; i++) {
    if (prv_slot_is_chrono(&timer_slots[i])) {
      chrono[chrono_count++] = i;
    } else {
      countdown[countdown_count++] = i;
    }
  }

  // Sort countdown timers ascending by remaining ms (soonest first)
  for (uint8_t i = 1; i < countdown_count; i++) {
    uint8_t key = countdown[i];
    int64_t rem_key = timer_slots[key].length_ms - prv_slot_elapsed_ms(&timer_slots[key]);
    int8_t j = (int8_t)i - 1;
    while (j >= 0) {
      int64_t rem_j = timer_slots[countdown[j]].length_ms - prv_slot_elapsed_ms(&timer_slots[countdown[j]]);
      if (rem_j <= rem_key) break;
      countdown[j + 1] = countdown[j];
      j--;
    }
    countdown[j + 1] = key;
  }

  // Sort stopwatches descending by elapsed ms (longest running first)
  for (uint8_t i = 1; i < chrono_count; i++) {
    uint8_t key = chrono[i];
    int64_t ela_key = prv_slot_elapsed_ms(&timer_slots[key]);
    int8_t j = (int8_t)i - 1;
    while (j >= 0) {
      int64_t ela_j = prv_slot_elapsed_ms(&timer_slots[chrono[j]]);
      if (ela_j >= ela_key) break;
      chrono[j + 1] = chrono[j];
      j--;
    }
    chrono[j + 1] = key;
  }

  // Combine: countdown first, then stopwatches
  *out_count = 0;
  for (uint8_t i = 0; i < countdown_count; i++) {
    out_indices[(*out_count)++] = countdown[i];
  }
  for (uint8_t i = 0; i < chrono_count; i++) {
    out_indices[(*out_count)++] = chrono[i];
  }
}

// Get the value that the Timer List shows for a slot
int64_t timer_slot_display_ms(uint8_t idx, bool *overtime) {
  Timer *t = &timer_slots[idx];
  int64_t elapsed = t->is_paused ? t->start_ms : (int64_t)epoch() - t->start_ms;
  int64_t remaining = t->length_ms - elapsed;
  // An ended countdown counts up its overtime; a stopwatch has length 0
  *overtime = remaining <= 0 && t->length_ms > 0;
  return remaining > 0 ? remaining : -remaining;
}

// Format ms as "MM:SS", or "HH:MM:SS" from one hour
void timer_format_list_time(char *buf, size_t len, int64_t ms) {
  uint32_t total_sec = (uint32_t)(ms / 1000);
  uint32_t hr  = total_sec / 3600;
  uint32_t min = (total_sec % 3600) / 60;
  uint32_t sec = total_sec % 60;
  if (hr > 0) {
    snprintf(buf, len, "%02lu:%02lu:%02lu", (unsigned long)hr, (unsigned long)min,
             (unsigned long)sec);
  } else {
    snprintf(buf, len, "%02lu:%02lu", (unsigned long)min, (unsigned long)sec);
  }
}

// Format the value line of a slot's Timer List row
void timer_slot_format_list_value(uint8_t idx, char *buf, size_t len) {
  bool overtime;
  int64_t value = timer_slot_display_ms(idx, &overtime);
  if (!overtime) {
    timer_format_list_time(buf, len, value);
    return;
  }
  // An ended countdown: its length, then "+" and the overtime
  char length_buf[12];
  char overtime_buf[12];
  timer_format_list_time(length_buf, sizeof(length_buf), timer_slots[idx].length_ms);
  timer_format_list_time(overtime_buf, sizeof(overtime_buf), value);
  snprintf(buf, len, "%s+%s", length_buf, overtime_buf);
}
