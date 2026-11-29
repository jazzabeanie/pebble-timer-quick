// @file drawing.h
// @brief Main drawing code
//
// Contains all the drawing code for this app.
//
// @author Eric D. Phillips
// @date August 29, 2015
// @bugs No known bugs

#include <pebble.h>
#include "animation.h"
#include "drawing.h"
#include "main.h"
#include "settings.h"
#include "text_render.h"
#include "timer.h"
#include "utility.h"

// Drawing constants
// Progress ring
// Scale the center circle so the horizontal margin from the screen edge
// matches basalt (9 px) on rectangular devices and chalk (27 px) on round
// devices. Keeping this a compile-time constant lets MAIN_TEXT_BOUNDS and
// the header/footer geometry stay compile-time too.
#if defined(PBL_ROUND) && PBL_DISPLAY_WIDTH > 180
  #define CIRCLE_RADIUS (PBL_DISPLAY_WIDTH / 2 - 27)
#elif !defined(PBL_ROUND) && PBL_DISPLAY_WIDTH > 144
  #define CIRCLE_RADIUS (PBL_DISPLAY_WIDTH / 2 - 9)
#else
  #define CIRCLE_RADIUS 63
#endif
#define ANGLE_CHANGE_ANI_THRESHOLD 348
#define PROGRESS_ANI_DURATION 250
#define MAIN_TEXT_CIRCLE_RADIUS (CIRCLE_RADIUS - 7)
#define MAIN_TEXT_BOUNDS GRect(-MAIN_TEXT_CIRCLE_RADIUS, -MAIN_TEXT_CIRCLE_RADIUS / 2,\
 MAIN_TEXT_CIRCLE_RADIUS * 2, MAIN_TEXT_CIRCLE_RADIUS)
#define MAIN_TEXT_CIRCLE_RADIUS_EDIT (CIRCLE_RADIUS - 17)
#define MAIN_TEXT_BOUNDS_EDIT GRect(-MAIN_TEXT_CIRCLE_RADIUS_EDIT, \
 -MAIN_TEXT_CIRCLE_RADIUS_EDIT / 2, MAIN_TEXT_CIRCLE_RADIUS_EDIT * 2, MAIN_TEXT_CIRCLE_RADIUS_EDIT)
// Main Text
// Fields: [0]=edit-prefix, [1]=hr, [2]=':', [3]=min, [4]=':', [5]=sec, [6]=ms
#define TEXT_FIELD_COUNT 7
#define TEXT_FIELD_EDIT_SPACING 7
#define TEXT_FIELD_ANI_DURATION 140
// Focus Layer
#define FOCUS_FIELD_BORDER 5
#define FOCUS_FIELD_SHRINK_INSET 3
#define FOCUS_FIELD_SHRINK_DURATION 80
#define FOCUS_FIELD_ANI_DURATION 150
#define FOCUS_BOUNCE_ANI_HEIGHT 8
#define FOCUS_BOUNCE_ANI_DURATION 70
#define FOCUS_BOUNCE_ANI_SETTLE_DURATION 140
// Header and Name Text
#define HEADER_Y_OFFSET 2
#define HEADER_FONT_HEIGHT 18
#define NAME_Y_OFFSET (HEADER_Y_OFFSET + HEADER_FONT_HEIGHT + 1)
#define FOOTER_Y_OFFSET -39

// Main drawing state description, used to determine changes in state
typedef struct {
  ControlMode   control_mode;   //< The timer control mode at that state
  uint8_t       hr_digits;      //< The number of digits used by the hours
  uint8_t       min_digits;     //< The number of digits used by the minutes
  bool          show_ms;        //< Whether the millisecond field is shown (paused chrono < 1h)
} DrawState;

// Main data
static struct {
  Layer       *layer;             //< The main layer being drawn on, used to force a refresh
  int32_t     progress_angle;     //< The current angle of the progress ring
  DrawState   draw_state;         //< An arbitrary description of the main drawing state
  GRect       text_fields[TEXT_FIELD_COUNT];      //< The number of text fields (hr : min : sec)
  GRect       focus_field;        //< The selection field layer
  GColor      fore_color;         //< Color of text
  GColor      mid_color;          //< Color of center
  GColor      ring_color;         //< Color of ring
  GColor      back_color;         //< Color behind ring
#if BUTTON_ICONS_FEATURE
  GBitmap     *reset_icon;        //< The reset icon to show when the timer is vibrating
  GBitmap     *pause_icon;        //< The pause icon to show when the timer is vibrating
  GBitmap     *silence_icon;      //< The silence icon to show when the timer is vibrating
  GBitmap     *snooze_icon;       //< The snooze icon to show when the timer is vibrating
  // Button action icons
  GBitmap     *icon_plus_1hr;
  GBitmap     *icon_plus_20min;
  GBitmap     *icon_plus_5min;
  GBitmap     *icon_plus_1min;
  GBitmap     *icon_plus_30sec;
  GBitmap     *icon_plus_20sec;
  GBitmap     *icon_plus_5sec;
  GBitmap     *icon_plus_1sec;
  GBitmap     *icon_reset;
  GBitmap     *icon_quit;
  GBitmap     *icon_edit;
  GBitmap     *icon_to_bg;
  GBitmap     *icon_details;
  GBitmap     *icon_repeat_enable;
  GBitmap     *icon_plus_20_rep;
  GBitmap     *icon_plus_5_rep;
  GBitmap     *icon_plus_1_rep;
  GBitmap     *icon_reset_count;
  GBitmap     *icon_direction;
  GBitmap     *play_icon;
  // Minus (reverse direction) icons
  GBitmap     *icon_minus_1hr;
  GBitmap     *icon_minus_20min;
  GBitmap     *icon_minus_5min;
  GBitmap     *icon_minus_1min;
  GBitmap     *icon_plus_60sec;
  GBitmap     *icon_minus_60sec;
  GBitmap     *icon_minus_20sec;
  GBitmap     *icon_minus_5sec;
  GBitmap     *icon_minus_1sec;
  // Mode-indicator icons for swap-back-select feature
  GBitmap     *icon_edit_min;
  GBitmap     *icon_edit_sec;
#endif  // BUTTON_ICONS_FEATURE
#ifdef PBL_MICROPHONE
  // Feedback icon shown when a voice rename is started while disconnected
  GBitmap     *no_phone_icon;
#endif
} drawing_data;


////////////////////////////////////////////////////////////////////////////////////////////////////
// Render Slot Override
//

#if LAP_FEATURE
// When >= 0, the render path reads this slot instead of the active slot (used
// by the lap flash to show the recorded lap without touching button context)
static int8_t s_slot_override = -1;

void drawing_set_slot_override(int8_t slot) {
  s_slot_override = slot;
}

int8_t drawing_get_slot_override(void) {
  return s_slot_override;
}

// When >= 0, the render path shows the running active timer as it was at this
// epoch time (ms). Used from Select press-down on a running lap stopwatch
// until the press resolves, so the display shows the value the lap or the
// pause will use.
static int64_t s_freeze_ms = -1;
// The active timer's real start_ms while the freeze is applied (see below)
static int64_t s_freeze_saved_start_ms;
static bool s_freeze_applied = false;

void drawing_set_freeze_ms(int64_t at_ms) {
  s_freeze_ms = at_ms;
}

void drawing_clear_freeze(void) {
  s_freeze_ms = -1;
}

// Point the timer module's slot indirection at the override for the duration
// of one synchronous render/update call. The app is single-threaded, so the
// swap cannot be observed by button handlers: it is always restored before
// the render call returns, and only the drawing code performs it.
//
// The freeze uses the same window: it shows the running active timer as
// paused at the freeze time. A paused timer draws its stored value with
// milliseconds, which is the frozen frame. A lap flash frame (slot override)
// and a paused timer are left as they are.
static uint8_t prv_apply_slot_override(void) {
  uint8_t saved = timer_get_active_slot();
  if (s_slot_override >= 0) {
    timer_set_active_slot((uint8_t)s_slot_override);
  } else if (s_freeze_ms >= 0 && !timer_data.is_paused) {
    s_freeze_saved_start_ms = timer_data.start_ms;
    timer_data.start_ms = s_freeze_ms - timer_data.start_ms;
    timer_data.is_paused = true;
    s_freeze_applied = true;
  }
  return saved;
}

static void prv_restore_slot(uint8_t saved) {
  if (s_freeze_applied) {
    timer_data.start_ms = s_freeze_saved_start_ms;
    timer_data.is_paused = false;
    s_freeze_applied = false;
  }
  timer_set_active_slot(saved);
}

// True while a frozen frame is drawn: the timer reads as paused, but it runs
#define prv_is_frozen_frame() (s_freeze_applied)
#else
// Without the lap feature there is no render override
#define prv_apply_slot_override() 0
#define prv_restore_slot(saved) ((void)(saved))
#define prv_is_frozen_frame() (false)
#endif  // LAP_FEATURE


////////////////////////////////////////////////////////////////////////////////////////////////////
// Sub Texts
//

// Format the header text for the current render slot into buf
static void prv_format_header_text(char *buf, size_t buf_size) {
  if (main_get_control_mode() == ControlModeNew || main_get_control_mode() == ControlModeEditSec || main_get_control_mode() == ControlModeEditRepeat) {
    if (main_is_editing_existing_timer()) {
      snprintf(buf, buf_size, "Edit");
    } else {
      snprintf(buf, buf_size, "New");
    }
  } else if (timer_is_chrono()) {
#if LAP_FEATURE
    if (settings_get_lap_stopwatch_enabled() && timer_get_length_ms() == 0) {
      // Lap Stopwatch: show the total elapsed since first start, prefixed
      // with the count-up arrow (the main value shows the current split)
      int64_t total_seconds = timer_get_value_ms() / 1000;
      int hours = total_seconds / 3600;
      int minutes = (total_seconds % 3600) / 60;
      int seconds = total_seconds % 60;

      if (hours > 0) {
          snprintf(buf, buf_size, "-->%02d:%02d:%02d", hours, minutes, seconds);
      } else {
          snprintf(buf, buf_size, "-->%02d:%02d", minutes, seconds);
      }
    } else if (timer_get_length_ms() == 0) {
      // Genuine stopwatch (length_ms == 0), not an overtime countdown (which
      // keeps length_ms > 0 and falls through to the base-length branch
      // below): show the time of day it was started, prefixed with "@"
      // (disambiguates from the overtime countdown's base-length header,
      // which also ends in "-->") and suffixed with the count-up arrow.
      // Paused stopwatches reuse the same epoch()-minus-elapsed formula, so
      // the shown start time drifts forward for however long they've been
      // paused (accepted trade-off; see design.md Open Questions).
      time_t start_time = epoch() / MSEC_IN_SEC - timer_get_value_ms() / MSEC_IN_SEC;
      struct tm start_tm = *localtime(&start_time);
      char time_buf[8];
      strftime(time_buf, sizeof(time_buf), clock_is_24h_style() ? "%k:%M" : "%l:%M", &start_tm);
      snprintf(buf, buf_size, "@%s-->", time_buf);
    } else {
#else
    {
#endif
      // Calculate and format the total timer length (also the header for an
      // overtime countdown, unchanged regardless of the Lap Stopwatch
      // setting since it was never a genuine 0-length stopwatch)
      int64_t total_ms = timer_get_length_ms();
      int64_t total_seconds = total_ms / 1000;
      int hours = total_seconds / 3600;
      int minutes = (total_seconds % 3600) / 60;
      int seconds = total_seconds % 60;

      if (hours > 0) {
          snprintf(buf, buf_size, "%02d:%02d:%02d-->", hours, minutes, seconds);
      } else {
          snprintf(buf, buf_size, "%02d:%02d-->", minutes, seconds);
      }
    }
  } else {
    // Calculate and format the total timer length
    int64_t total_ms = timer_get_length_ms();
    int64_t total_seconds = total_ms / 1000;
    int hours = total_seconds / 3600;
    int minutes = (total_seconds % 3600) / 60;
    int seconds = total_seconds % 60;

    if (hours > 0) {
        snprintf(buf, buf_size, "%02d:%02d:%02d", hours, minutes, seconds);
    } else {
        snprintf(buf, buf_size, "%02d:%02d", minutes, seconds);
    }
  }
}

// Draw header text
static void prv_render_header_text(GContext *ctx, GRect bounds) {
  // calculate bounds
  bounds.origin = grect_center_point(&bounds);
  bounds.origin.x -= CIRCLE_RADIUS;
  bounds.origin.y -= (CIRCLE_RADIUS - HEADER_Y_OFFSET);
  bounds.size.w = CIRCLE_RADIUS * 2;
  bounds.size.h = CIRCLE_RADIUS / 2;
  // draw text
  static char s_time_buffer[24]; // Buffer for formatted time
  prv_format_header_text(s_time_buffer, sizeof(s_time_buffer));
  graphics_draw_text(ctx, s_time_buffer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), bounds,
    GTextOverflowModeFill, GTextAlignmentCenter, NULL);
}

// Draw timer name below the header
static void prv_render_name_text(GContext *ctx, GRect bounds) {
  bounds.origin = grect_center_point(&bounds);
  bounds.origin.x -= CIRCLE_RADIUS;
  bounds.origin.y -= (CIRCLE_RADIUS - NAME_Y_OFFSET);
  bounds.size.w = CIRCLE_RADIUS * 2;
  bounds.size.h = CIRCLE_RADIUS / 3;
  graphics_draw_text(ctx, timer_data.name, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), bounds,
    GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

// Draw footer text
static void prv_render_footer_text(GContext *ctx, GRect bounds) {
  // calculate bounds
  bounds.origin = grect_center_point(&bounds);
  bounds.origin.x -= CIRCLE_RADIUS;
  bounds.origin.y += CIRCLE_RADIUS + FOOTER_Y_OFFSET;
  bounds.size.w = CIRCLE_RADIUS * 2;
  bounds.size.h = CIRCLE_RADIUS / 2;
  // calculate text
  char buff[10];
  // in timer mode, get time
  time_t end_time = epoch() / MSEC_IN_SEC;
  if (main_get_control_mode() != ControlModeCounting && !timer_is_chrono()) {
    end_time += timer_get_value_ms() / MSEC_IN_SEC;
  }
  // format to readable time
  struct tm end_tm = *localtime(&end_time);
  strftime(buff, sizeof(buff), clock_is_24h_style() ? "%k:%M" : "%l:%M", &end_tm);
  // draw text
  graphics_draw_text(ctx, buff, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD), bounds,
    GTextOverflowModeFill, GTextAlignmentCenter, NULL);
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Main Text
//

// Returns true if the paused-stopwatch millisecond display applies: chrono mode,
// paused, and under one hour (hr == 0) so the on-screen digit count stays small.
static bool prv_show_ms(uint16_t hr) {
  return timer_is_chrono() && timer_is_paused() && hr == 0;
}

// Populate the seconds field (buff_sec) and millisecond field (buff_ms).
// When the millisecond display applies, seconds are shown at full precision
// (bypassing the REDUCE_SCREEN_UPDATES power degradation) and the ms field holds
// ".mmm"; otherwise the ms field is empty and the seconds field follows the
// normal (possibly power-degraded) logic so the running display is unchanged.
static void prv_format_sec_ms_fields(char *buff_sec, size_t sec_n,
                                     char *buff_ms, size_t ms_n,
                                     uint16_t hr, uint16_t sec) {
  if (prv_show_ms(hr)) {
    snprintf(buff_sec, sec_n, "%02d", sec);
    snprintf(buff_ms, ms_n, ".%03d", timer_get_ms_part());
    return;
  }
  buff_ms[0] = '\0';
#if REDUCE_SCREEN_UPDATES
  int64_t val = timer_get_value_ms();
  if (main_is_interaction_active() || main_is_last_interaction_down()) {
     snprintf(buff_sec, sec_n, "%02d", sec);
  } else if (val > 5 * MSEC_IN_MIN) {
     snprintf(buff_sec, sec_n, "__");
  } else if (val >= 30 * MSEC_IN_SEC) {
     snprintf(buff_sec, sec_n, "%d_", sec / 10);
  } else {
     snprintf(buff_sec, sec_n, "%02d", sec);
  }
#else
  snprintf(buff_sec, sec_n, "%02d", sec);
#endif
}

// True when the timer is an expired countdown counting up its overtime: its
// value has a "+" in front, so it does not look like a stopwatch
static bool prv_is_overtime(void) {
  return main_get_control_mode() == ControlModeCounting && timer_is_chrono() &&
         timer_get_length_ms() > 0;
}

// Update main text drawing state
static void prv_main_text_update_state(Layer *layer) {
  // get properties
  GRect bounds = layer_get_bounds(layer);
  // calculate time parts
  uint16_t hr, min, sec;
  timer_get_time_parts(&hr, &min, &sec);
  // convert to strings
  char buff[TEXT_FIELD_COUNT][8] = {{'\0'}};
  if (main_get_control_mode() == ControlModeNew || main_get_control_mode() == ControlModeEditSec) {
    snprintf(buff[0], sizeof(buff[0]), "-");
  } else if (prv_is_overtime()) {
    snprintf(buff[0], sizeof(buff[0]), "+");
  }
  if (hr) {
    snprintf(buff[1], sizeof(buff[1]), "%d", hr);
  }
  snprintf(buff[2], sizeof(buff[2]), "%s", hr ? ":" : "\0");
  snprintf(buff[3], sizeof(buff[3]), hr ? "%02d" : "%d", min);
  snprintf(buff[4], sizeof(buff[4]), ":");
  prv_format_sec_ms_fields(buff[5], sizeof(buff[5]), buff[6], sizeof(buff[6]), hr, sec);

  // APP_LOG(APP_LOG_LEVEL_DEBUG, "Render Mode: %d | Buffers: [%s][%s][%s][%s][%s][%s][%s] (prv_main_text_update_state)",
  //         main_get_control_mode(),
  //         buff[0], buff[1], buff[2], buff[3], buff[4], buff[5], buff[6]);

  // calculate new sizes for all text elements
  char tot_buff[64];
  snprintf(tot_buff, sizeof(tot_buff), "%s%s%s%s%s%s%s", buff[0], buff[1], buff[2], buff[3], buff[4], buff[5], buff[6]);

  // Emit the rendered main-text string for functional tests. This runs only when
  // the draw state actually changes (see prv_update_draw_state), so it does not
  // flood the log channel the way the per-frame render path would.
#if LAP_FEATURE
  // The header (total / base length) and rendered slot are included so tests
  // can verify the split/total display model.
  char hdr_buff[24];
  prv_format_header_text(hdr_buff, sizeof(hdr_buff));
  TEST_LOG(APP_LOG_LEVEL_DEBUG, "TEST_STATE:display,disp=%s,hdr=%s,slot=%d",
           tot_buff, hdr_buff, (int)timer_get_active_slot());
#else
  TEST_LOG(APP_LOG_LEVEL_DEBUG, "TEST_STATE:display,disp=%s", tot_buff);
#endif

  // APP_LOG(APP_LOG_LEVEL_DEBUG, "tot_buff: %s (prv_main_text_update_state)", tot_buff);

  uint16_t font_size = text_render_get_max_font_size(tot_buff, MAIN_TEXT_BOUNDS);
  // APP_LOG(APP_LOG_LEVEL_DEBUG, "font_size: %u (prv_main_text_update_state)", font_size);

  // calculate new size for each text element
  GRect total_bounds = GRectZero;
  GRect field_bounds[TEXT_FIELD_COUNT];
  for (uint8_t ii = 0; ii < TEXT_FIELD_COUNT; ii++) {
    field_bounds[ii] = text_render_get_content_bounds(buff[ii], font_size);
    total_bounds.size.w += field_bounds[ii].size.w;
  }
  total_bounds.size.h = field_bounds[TEXT_FIELD_COUNT - 1].size.h;
  total_bounds.origin.x = (bounds.size.w - total_bounds.size.w) / 2;
  total_bounds.origin.y = (bounds.size.h - total_bounds.size.h) / 2;
  // calculate positions for all text elements
  field_bounds[0].origin = total_bounds.origin;
  for (uint8_t ii = 0; ii < TEXT_FIELD_COUNT - 1; ii++) {
    field_bounds[ii + 1].origin.x = field_bounds[ii].origin.x + field_bounds[ii].size.w;
    field_bounds[ii + 1].origin.y = total_bounds.origin.y;
  }
  // animate to new positions. The running animation of a field is replaced,
  // not added to: each animation holds heap until it ends, and a few layout
  // changes in quick succession would otherwise fill the heap on aplite.
  for (uint8_t ii = 0; ii < TEXT_FIELD_COUNT; ii++) {
    animation_stop(&drawing_data.text_fields[ii]);
    animation_grect_start(&drawing_data.text_fields[ii], field_bounds[ii],
      TEXT_FIELD_ANI_DURATION, 0, CurveSinEaseOut);
  }

}

// Draw main text onto drawing context
static void prv_render_main_text(GContext *ctx, GRect bounds) {
  // get time parts
  uint16_t hr, min, sec;
  timer_get_time_parts(&hr, &min, &sec);
  // convert to strings
  char buff[TEXT_FIELD_COUNT][8] = {{'\0'}};
  if ((main_get_control_mode() == ControlModeNew || main_get_control_mode() == ControlModeEditSec) && timer_data.length_ms == 0) {
    snprintf(buff[0], sizeof(buff[0]), "-");
  } else if (prv_is_overtime()) {
    snprintf(buff[0], sizeof(buff[0]), "+");
  }
  if (hr) {
    snprintf(buff[1], sizeof(buff[1]), "%d", hr);
  }
  snprintf(buff[2], sizeof(buff[2]), "%s", hr ? ":" : "\0");
  snprintf(buff[3], sizeof(buff[3]), hr ? "%02d" : "%d", min);
  snprintf(buff[4], sizeof(buff[4]), ":");
  prv_format_sec_ms_fields(buff[5], sizeof(buff[5]), buff[6], sizeof(buff[6]), hr, sec);

  // APP_LOG(APP_LOG_LEVEL_DEBUG, "Render Mode: %d | Buffers: [%s][%s][%s][%s][%s][%s][%s]",
  //         main_get_control_mode(),
  //         buff[0], buff[1], buff[2], buff[3], buff[4], buff[5], buff[6]);

  // draw the main text elements in their respective bounds
  for (uint8_t ii = 0; ii < TEXT_FIELD_COUNT; ii++) {
    text_render_draw_scalable_text(ctx, buff[ii], drawing_data.text_fields[ii]);
  }
}

// Animation update callback
static void prv_animation_update_callback(void) {
  // refresh
  layer_mark_dirty(drawing_data.layer);
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Progress Ring
//

// Draw progress ring
static void prv_render_progress_ring(GContext *ctx, GRect bounds) {
  // calculate ring bounds size
  int32_t gr_angle = atan2_lookup(bounds.size.h, bounds.size.w);
  int32_t radius = (bounds.size.h / 2) * TRIG_MAX_RATIO / sin_lookup(gr_angle);
  bounds.origin.x += bounds.size.w / 2 - radius;
  bounds.origin.y += bounds.size.h / 2 - radius;
  bounds.size.w = bounds.size.h = radius * 2;
  // draw ring on context
  int32_t angle_1 = drawing_data.progress_angle;
  int32_t angle_2 = TRIG_MAX_ANGLE;
  graphics_context_set_fill_color(ctx, drawing_data.back_color);
  graphics_fill_radial(ctx, bounds, GOvalScaleModeFillCircle, radius, angle_1, angle_2);
}

// Update the progress ring position based on the current and total values
static void prv_progress_ring_update(void) {
  // calculate new angle
  int32_t new_angle = TRIG_MAX_ANGLE * timer_get_value_ms() / timer_get_length_ms();
  if (timer_is_chrono()) {
    new_angle = TRIG_MAX_ANGLE * (timer_get_value_ms() % MSEC_IN_MIN) / MSEC_IN_MIN;
  }
  // check if large angle and animate
  animation_stop(&drawing_data.progress_angle);
#if REDUCE_SCREEN_UPDATES
  bool should_animate = false;
  // Only animate if we are updating frequently (less than 30 seconds remaining)
  if (timer_get_value_ms() < 30 * MSEC_IN_SEC || main_is_interaction_active() || main_is_last_interaction_down()) {
    should_animate = true;
  }
#else
  bool should_animate = true;
#endif

  if (timer_is_paused()) {
    should_animate = false;
  }

  if (should_animate && abs(new_angle - drawing_data.progress_angle) >= ANGLE_CHANGE_ANI_THRESHOLD) {
    animation_int32_start(&drawing_data.progress_angle, new_angle, PROGRESS_ANI_DURATION, 0,
      CurveSinEaseOut);
  } else {
    drawing_data.progress_angle = new_angle;
  }
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Drawing State Changes
//

// Compare two different TextStates, return true if conditions are met for a refresh
static bool prv_text_state_compare(DrawState text_state_1, DrawState text_state_2) {
  return text_state_1.control_mode == text_state_2.control_mode && // if control modes are different
          (text_state_1.control_mode == ControlModeCounting &&     // if in counting mode
           text_state_1.hr_digits == text_state_2.hr_digits &&
           text_state_1.min_digits == text_state_2.min_digits &&
           text_state_1.show_ms == text_state_2.show_ms) &&        // ms field appearing/disappearing forces re-layout
          text_state_2.hr_digits < 3; // on first start hr is set to 99 to force refresh
}

// Create a state description
static DrawState prv_draw_state_create(void) {
  // get states
  uint16_t hr, min, sec;
  timer_get_time_parts(&hr, &min, &sec);
  return (DrawState) {
    .control_mode = main_get_control_mode(),
    .hr_digits = (uint8_t)(hr > 0) + (uint8_t)(hr > 9) + (uint8_t)(hr > 99),
    .min_digits = (uint8_t)(min > 0) + (uint8_t)(min > 9),
    .show_ms = prv_show_ms(hr),
  };
}

// Check for draw state changes and update drawing accordingly
static void prv_update_draw_state(Layer *layer) {
  // check for changes in the states of things
  DrawState cur_draw_state = prv_draw_state_create();
  if (!prv_text_state_compare(cur_draw_state, drawing_data.draw_state)) {
    drawing_data.draw_state = cur_draw_state;
    // update text state
    prv_main_text_update_state(layer);
  }
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Button Action Icons
//

#if BUTTON_ICONS_FEATURE
// Icon position constants
#define ICON_STANDARD_SIZE 25
#define ICON_SMALL_SIZE 15

// Icon positions, computed from layer bounds so the layout adapts to any
// supported screen size (basalt 144x168, emery 200x228, chalk 180x180,
// gabbro 260x260, etc.) without hard-coding per-platform coordinates.
typedef struct {
  int16_t back_x, back_y;
  int16_t up_x, up_y;
  int16_t select_x, select_y;
  int16_t down_x, down_y;
  int16_t long_up_x, long_up_y;
  int16_t long_select_x, long_select_y;
  int16_t long_down_x, long_down_y;
} IconPositions;

static IconPositions prv_compute_icon_positions(GRect bounds) {
  IconPositions p;
  const int16_t w = bounds.size.w;
  const int16_t h = bounds.size.h;
#ifdef PBL_ROUND
  // Round displays: icons sit near the edge of the screen at clock
  // positions. Reference layout is chalk (180x180). For larger round
  // displays, push each icon outward along its radial direction from
  // center by (screen_radius - 90) so the visual margin from the round
  // screen edge matches chalk.
  const int16_t cx = w / 2;
  const int16_t cy = h / 2;
  #if PBL_DISPLAY_WIDTH >= 260
  // Gabbro (260x260): chalk offsets extended radially by +40 px.
  p.back_x        = cx + -127; p.back_y        = cy + -17;
  p.up_x          = cx +   80; p.up_y          = cy + -83;
  p.select_x      = cx +  110; p.select_y      = cy + -11;
  p.down_x        = cx +   86; p.down_y        = cy +  48;
  p.long_up_x     = cx +   42; p.long_up_y     = cy + -114;
  p.long_select_x = cx +   96; p.long_select_y = cy + -12;
  p.long_down_x   = cx +   45; p.long_down_y   = cy +  97;
  #else
  p.back_x        = cx + -87; p.back_y        = cy + -12;
  p.up_x          = cx +  53; p.up_y          = cy + -54;
  p.select_x      = cx +  73; p.select_y      = cy +  -7;
  p.down_x        = cx +  53; p.down_y        = cy +  29;
  p.long_up_x     = cx +  28; p.long_up_y     = cy + -76;
  p.long_select_x = cx +  56; p.long_select_y = cy +  -7;
  p.long_down_x   = cx +  28; p.long_down_y   = cy +  61;
  #endif
#else
  // Rectangular displays: anchor icons to the edges. Offsets reproduce the
  // original basalt (144x168) layout and extend naturally to emery (200x228).
  p.back_x        = 5;
  p.back_y        = 10;
  p.up_x          = w - 30;
  p.up_y          = 10;
  p.select_x      = w - 17;
  p.select_y      = (h - 16) / 2;
  p.down_x        = w - 30;
  p.down_y        = h - 35;
  p.long_up_x     = p.up_x - 17;
  p.long_up_y     = p.up_y;
  p.long_select_x = p.select_x - 17;
  p.long_select_y = p.select_y;
  p.long_down_x   = p.down_x - 17;
  p.long_down_y   = p.down_y + 12;
#endif
  return p;
}

#endif  // BUTTON_ICONS_FEATURE

#if BUTTON_ICONS_FEATURE || defined(PBL_MICROPHONE)
// Draw a bitmap icon at a given position
static void prv_draw_icon(GContext *ctx, GBitmap *icon, int16_t x, int16_t y, int16_t w, int16_t h) {
  if (icon) {
    graphics_draw_bitmap_in_rect(ctx, icon, GRect(x, y, w, h));
  }
}
#endif

// Whether the repeat counter ("<n>x") is currently shown. In EditRepeat it
// flashes on a 1-second cycle (visible for the first half); elsewhere it shows
// only while more than one repeat remains. Both the counter itself and the
// icon-overlap avoidance depend on this, so they share one definition.
static bool prv_is_repeat_counter_visible(void) {
  if (!timer_data.is_repeating) {
    return false;
  }
  if (main_get_control_mode() == ControlModeEditRepeat) {
    uint64_t delta = epoch() - main_get_last_interaction_time();
    return (delta % 1000) < 500;
  }
  return timer_data.repeat_count > 1;
}

#if BUTTON_ICONS_FEATURE
// New/EditSec mode: increment/decrement icons (direction-dependent) plus the
// direction and quit long-press icons.
static void prv_draw_edit_icons(GContext *ctx, const IconPositions *pos, ControlMode mode,
                                bool repeat_counter_visible) {
  const int16_t icon_back_x = pos->back_x;
  const int16_t icon_back_y = pos->back_y;
  const int16_t icon_up_x = pos->up_x;
  const int16_t icon_up_y = pos->up_y;
  const int16_t icon_select_x = pos->select_x;
  const int16_t icon_select_y = pos->select_y;
  const int16_t icon_down_x = pos->down_x;
  const int16_t icon_down_y = pos->down_y;
  const int16_t long_up_x = pos->long_up_x;
  const int16_t long_up_y = pos->long_up_y;
  const int16_t long_down_x = pos->long_down_x;
  const int16_t long_down_y = pos->long_down_y;

  bool is_reverse = main_is_reverse_direction();
  if (settings_get_show_increment_icons()) {
    bool swap = settings_get_swap_back_and_select_long();
    if (mode == ControlModeNew) {
      if (swap) {
        prv_draw_icon(ctx, drawing_data.icon_edit_min, icon_back_x, icon_back_y,
                      ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      } else if (is_reverse) {
        prv_draw_icon(ctx, drawing_data.icon_minus_1hr, icon_back_x, icon_back_y,
                      ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      } else {
        prv_draw_icon(ctx, drawing_data.icon_plus_1hr, icon_back_x, icon_back_y,
                      ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      }
      if (!repeat_counter_visible) {
        prv_draw_icon(ctx, is_reverse ? drawing_data.icon_minus_20min : drawing_data.icon_plus_20min,
                      icon_up_x, icon_up_y, ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      }
      prv_draw_icon(ctx, is_reverse ? drawing_data.icon_minus_5min : drawing_data.icon_plus_5min,
                    icon_select_x, icon_select_y, ICON_SMALL_SIZE, ICON_SMALL_SIZE);
      prv_draw_icon(ctx, is_reverse ? drawing_data.icon_minus_1min : drawing_data.icon_plus_1min,
                    icon_down_x, icon_down_y, ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
    } else {
      // EditSec
      if (swap) {
        prv_draw_icon(ctx, drawing_data.icon_edit_sec, icon_back_x, icon_back_y,
                      ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      } else if (is_reverse) {
        prv_draw_icon(ctx, drawing_data.icon_minus_60sec, icon_back_x, icon_back_y,
                      ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      } else {
        prv_draw_icon(ctx, drawing_data.icon_plus_60sec, icon_back_x, icon_back_y,
                      ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      }
      if (!repeat_counter_visible) {
        prv_draw_icon(ctx, is_reverse ? drawing_data.icon_minus_20sec : drawing_data.icon_plus_20sec,
                      icon_up_x, icon_up_y, ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
      }
      prv_draw_icon(ctx, is_reverse ? drawing_data.icon_minus_5sec : drawing_data.icon_plus_5sec,
                    icon_select_x, icon_select_y, ICON_SMALL_SIZE, ICON_SMALL_SIZE);
      prv_draw_icon(ctx, is_reverse ? drawing_data.icon_minus_1sec : drawing_data.icon_plus_1sec,
                    icon_down_x, icon_down_y, ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
    }
  }
  // Long press icons for New/EditSec
  if (settings_get_show_direction_icon()) {
    prv_draw_icon(ctx, drawing_data.icon_direction, long_up_x, long_up_y,
                  ICON_SMALL_SIZE, ICON_SMALL_SIZE);
  }
  if (settings_get_show_quit_icon()) {
    prv_draw_icon(ctx, drawing_data.icon_quit, long_down_x, long_down_y,
                  ICON_SMALL_SIZE, ICON_SMALL_SIZE);
  }
}

// Counting mode: background/edit/play-pause/details icons plus the repeat-enable
// and quit long-press icons.
static void prv_draw_counting_icons(GContext *ctx, const IconPositions *pos, bool is_paused,
                                    bool is_chrono, bool repeat_counter_visible) {
  const int16_t icon_back_x = pos->back_x;
  const int16_t icon_back_y = pos->back_y;
  const int16_t icon_up_x = pos->up_x;
  const int16_t icon_up_y = pos->up_y;
  const int16_t icon_select_x = pos->select_x;
  const int16_t icon_select_y = pos->select_y;
  const int16_t icon_down_x = pos->down_x;
  const int16_t icon_down_y = pos->down_y;
  const int16_t long_up_x = pos->long_up_x;
  const int16_t long_up_y = pos->long_up_y;
  const int16_t long_down_x = pos->long_down_x;
  const int16_t long_down_y = pos->long_down_y;

  if (settings_get_show_to_bg_icon()) {
    prv_draw_icon(ctx, drawing_data.icon_to_bg, icon_back_x, icon_back_y,
                  ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
  }
  // Hide Edit icon when repeat counter is visible to prevent overlap
  if (!repeat_counter_visible && settings_get_show_edit_icon()) {
    prv_draw_icon(ctx, drawing_data.icon_edit, icon_up_x, icon_up_y,
                  ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
  }
  if (settings_get_show_play_pause_icon()) {
    if (is_paused) {
      prv_draw_icon(ctx, drawing_data.play_icon, icon_select_x, icon_select_y,
                    ICON_SMALL_SIZE, ICON_SMALL_SIZE);
    } else {
      prv_draw_icon(ctx, drawing_data.pause_icon, icon_select_x, icon_select_y,
                    ICON_SMALL_SIZE, ICON_SMALL_SIZE);
    }
  }
  if (settings_get_show_details_icon()) {
    prv_draw_icon(ctx, drawing_data.icon_details, icon_down_x, icon_down_y,
                  ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
  }
  // Long press icons
  if (!is_chrono && settings_get_show_repeat_enable_icon()) {
    prv_draw_icon(ctx, drawing_data.icon_repeat_enable, long_up_x, long_up_y,
                  ICON_SMALL_SIZE, ICON_SMALL_SIZE);
  }
  if (settings_get_show_quit_icon()) {
    prv_draw_icon(ctx, drawing_data.icon_quit, long_down_x, long_down_y,
                  ICON_SMALL_SIZE, ICON_SMALL_SIZE);
  }
}

// EditRepeat mode: reset-count, +5-rep, and +1-rep icons.
static void prv_draw_edit_repeat_icons(GContext *ctx, const IconPositions *pos) {
  if (settings_get_show_increment_icons()) {
    prv_draw_icon(ctx, drawing_data.icon_reset_count, pos->back_x, pos->back_y,
                  ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
    // +20 rep icon intentionally not drawn - overlaps with repeat counter indicator
    prv_draw_icon(ctx, drawing_data.icon_plus_5_rep, pos->select_x, pos->select_y,
                  ICON_SMALL_SIZE, ICON_SMALL_SIZE);
    prv_draw_icon(ctx, drawing_data.icon_plus_1_rep, pos->down_x, pos->down_y,
                  ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
  }
}

// Draw action icons based on the current app state
static void prv_draw_action_icons(GContext *ctx, GRect bounds) {
  graphics_context_set_compositing_mode(ctx, GCompOpSet);

  if (timer_is_vibrating()) {
    // Alarm state icons are handled separately in drawing_render
    return;
  }

  const IconPositions pos = prv_compute_icon_positions(bounds);
  bool repeat_counter_visible = prv_is_repeat_counter_visible();
  ControlMode mode = main_get_control_mode();

  switch (mode) {
    case ControlModeNew:
    case ControlModeEditSec:
      prv_draw_edit_icons(ctx, &pos, mode, repeat_counter_visible);
      break;
    case ControlModeCounting:
      // A frozen frame keeps the icons of the running stopwatch
      prv_draw_counting_icons(ctx, &pos, timer_is_paused() && !prv_is_frozen_frame(),
                              timer_is_chrono(), repeat_counter_visible);
      break;
    case ControlModeEditRepeat:
      prv_draw_edit_repeat_icons(ctx, &pos);
      break;
    default:
      break;
  }
}
#endif  // BUTTON_ICONS_FEATURE


////////////////////////////////////////////////////////////////////////////////////////////////////
// API Implementation
//

// Create reset animation for focus layer
void drawing_start_reset_animation(void) {
  // create shrunken focus bounds and animate to new bounds
  GRect focus_to_bounds;
  focus_to_bounds = grect_inset(drawing_data.focus_field,
    GEdgeInsets1(FOCUS_FIELD_SHRINK_INSET));
  // shrinking animation
  animation_grect_start(&drawing_data.focus_field, focus_to_bounds,
    FOCUS_FIELD_SHRINK_DURATION, 0, CurveLinear);
  // return animation back to original size
  animation_grect_start(&drawing_data.focus_field, drawing_data.focus_field,
    FOCUS_FIELD_SHRINK_DURATION, BUTTON_HOLD_RESET_MS, CurveLinear);
}

// Render everything to the screen (runs with the slot override applied)
static void prv_render_internal(Layer *layer, GContext *ctx) {
  // get properties
  GRect bounds = layer_get_bounds(layer);
  // When a slot-limit warning is active (3-second overlay after creating a
  // timer near the limit, the at-capacity lap failure, or the "original"
  // phase of the lap flash near the limit), show the message instead of the
  // timer view.
#if LAP_FEATURE
  const char *warning = main_get_warning_message();
  if (warning) {
    graphics_context_set_fill_color(ctx, drawing_data.mid_color);
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    graphics_context_set_text_color(ctx, drawing_data.fore_color);
    GRect text_bounds = GRect(bounds.origin.x + 10, bounds.origin.y + bounds.size.h / 2 - 34,
                              bounds.size.w - 20, 68);
    graphics_draw_text(ctx, warning, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
      text_bounds, GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
    return;
  }
#endif
#ifdef PBL_MICROPHONE
  // When a voice rename is started while the phone is disconnected, show a
  // full-screen no-phone icon instead of the normal timer view.
  if (main_is_showing_no_phone()) {
    graphics_context_set_fill_color(ctx, GColorBlack);
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);
    if (drawing_data.no_phone_icon) {
      GRect icon_bounds = gbitmap_get_bounds(drawing_data.no_phone_icon);
      GPoint center = grect_center_point(&bounds);
      graphics_context_set_compositing_mode(ctx, GCompOpSet);
      prv_draw_icon(ctx, drawing_data.no_phone_icon,
                    center.x - icon_bounds.size.w / 2,
                    center.y - icon_bounds.size.h / 2,
                    icon_bounds.size.w, icon_bounds.size.h);
    }
    return;
  }
#endif
  // draw background
  // this is actually the ring, which is then covered up with the background
  graphics_context_set_fill_color(ctx, drawing_data.ring_color);
#ifdef PBL_BW
  graphics_fill_rect_grey(ctx, bounds);
#else
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
#endif
  prv_render_progress_ring(ctx, bounds);
  // draw main circle
  graphics_context_set_fill_color(ctx, drawing_data.mid_color);
  graphics_fill_circle(ctx, grect_center_point(&bounds), CIRCLE_RADIUS);
  // draw main text (drawn as filled and stroked path)
  graphics_context_set_stroke_color(ctx, drawing_data.fore_color);
  graphics_context_set_fill_color(ctx, drawing_data.fore_color);
  prv_render_main_text(ctx, bounds);
  // draw header, name, and footer text
  graphics_context_set_text_color(ctx, drawing_data.fore_color);
  prv_render_header_text(ctx, bounds);
  prv_render_name_text(ctx, bounds);
  prv_render_footer_text(ctx, bounds);

  // Draw button action icons
#if BUTTON_ICONS_FEATURE
  prv_draw_action_icons(ctx, bounds);
#endif

  // Draw repeat counter
  if (prv_is_repeat_counter_visible()) {
    char s_repeat_buffer[8];
    if (timer_data.repeat_count == 0) {
      snprintf(s_repeat_buffer, sizeof(s_repeat_buffer), "_x");
    } else {
      snprintf(s_repeat_buffer, sizeof(s_repeat_buffer), "%dx", timer_data.repeat_count);
    }
#ifdef PBL_ROUND
    GRect repeat_bounds = GRect(bounds.size.w - 65, 15, 50, 30);
#else
    GRect repeat_bounds = GRect(bounds.size.w - 50, 0, 50, 30);
#endif
    // Draw the repeat counter in black to match the other (black) icons on
    // color displays. On black-and-white displays the corner background is
    // dark, so keep it white there to stay visible.
    graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorBlack, GColorWhite));
    graphics_draw_text(ctx, s_repeat_buffer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
      repeat_bounds, GTextOverflowModeFill, GTextAlignmentRight, NULL);
    graphics_context_set_text_color(ctx, drawing_data.fore_color);
  }

#if BUTTON_ICONS_FEATURE
  if (timer_is_vibrating()) {
    // GCompOpSet respects the PNG's alpha (transparency) channel.
    // This assumes your icon resource is a PNG with a transparent background.
    graphics_context_set_compositing_mode(ctx, GCompOpSet);

    const IconPositions pos = prv_compute_icon_positions(bounds);

    if (settings_get_show_edit_icon()) {
      prv_draw_icon(ctx, drawing_data.icon_edit, pos.up_x, pos.up_y,
                    ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
    }
    if (settings_get_show_alarm_reset_icon()) {
      prv_draw_icon(ctx, drawing_data.icon_reset, pos.long_up_x, pos.long_up_y,
                    ICON_SMALL_SIZE, ICON_SMALL_SIZE);
    }
    if (settings_get_show_play_pause_icon()) {
      prv_draw_icon(ctx, drawing_data.pause_icon, pos.select_x, pos.select_y,
                    ICON_SMALL_SIZE, ICON_SMALL_SIZE);
    }
    if (settings_get_show_silence_icon()) {
      prv_draw_icon(ctx, drawing_data.silence_icon, pos.back_x, pos.back_y,
                    ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
    }
    if (settings_get_show_snooze_icon()) {
      prv_draw_icon(ctx, drawing_data.snooze_icon, pos.down_x, pos.down_y,
                    ICON_STANDARD_SIZE, ICON_STANDARD_SIZE);
    }

    // Set the mode back to default (Set) so it doesn't
    // affect other drawing operations.
    graphics_context_set_compositing_mode(ctx, GCompOpSet);
  }
#endif  // BUTTON_ICONS_FEATURE
}

// Render everything to the screen
void drawing_render(Layer *layer, GContext *ctx) {
  uint8_t saved_slot = prv_apply_slot_override();
  prv_render_internal(layer, ctx);
  prv_restore_slot(saved_slot);
}

// Update the drawing states and recalculate everythings positions
void drawing_update(void) {
  uint8_t saved_slot = prv_apply_slot_override();
  // update drawing state
  prv_update_draw_state(drawing_data.layer);
  // update progress ring angle
  prv_progress_ring_update();
  prv_restore_slot(saved_slot);
}

// Initialize the singleton drawing data
void drawing_initialize(Layer *layer) {
  // get properties
  GRect bounds = layer_get_bounds(layer);
  // set the layer
  drawing_data.layer = layer;
  // set visual states
  drawing_data.progress_angle = 0;
  for (uint8_t ii = 0; ii < TEXT_FIELD_COUNT; ii++) {
    drawing_data.text_fields[ii].origin = grect_center_point(&bounds);
    drawing_data.text_fields[ii].size = GSizeZero;
  }
  drawing_data.focus_field.origin = grect_center_point(&bounds);
  if (main_get_control_mode() == ControlModeCounting) {
    drawing_data.focus_field.origin.x = bounds.size.w;
  }
  drawing_data.focus_field.size = GSizeZero;
  // set initial draw state to something which guaranties a refresh
  drawing_data.draw_state = (DrawState) {
    .hr_digits = 99,
  };
  // set the colors
  drawing_data.fore_color = GColorBlack;
  drawing_data.mid_color = PBL_IF_COLOR_ELSE(GColorMintGreen, GColorWhite);
  drawing_data.ring_color = PBL_IF_COLOR_ELSE(GColorGreen, GColorWhite);
  drawing_data.back_color = PBL_IF_COLOR_ELSE(GColorLightGray, GColorBlack);
#if BUTTON_ICONS_FEATURE
  // load alarm icons
  drawing_data.reset_icon = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_REPEAT_ICON);
  drawing_data.pause_icon = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_PAUSE_ICON);
  drawing_data.silence_icon = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SILENCE_ICON);
  drawing_data.snooze_icon = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_SNOOZE_ICON);
  // load button action icons
  drawing_data.icon_plus_1hr = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_1HR);
  drawing_data.icon_plus_20min = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_20MIN);
  drawing_data.icon_plus_5min = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_5MIN);
  drawing_data.icon_plus_1min = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_1MIN);
  drawing_data.icon_plus_30sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_30SEC);
  drawing_data.icon_plus_20sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_20SEC);
  drawing_data.icon_plus_5sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_5SEC);
  drawing_data.icon_plus_1sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_1SEC);
  drawing_data.icon_reset = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_RESET);
  drawing_data.icon_quit = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_QUIT);
  drawing_data.icon_edit = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_EDIT);
  drawing_data.icon_to_bg = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_TO_BG);
  drawing_data.icon_details = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_DETAILS);
  drawing_data.icon_repeat_enable = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_REPEAT_ENABLE);
  drawing_data.icon_plus_20_rep = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_20_REP);
  drawing_data.icon_plus_5_rep = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_5_REP);
  drawing_data.icon_plus_1_rep = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_1_REP);
  drawing_data.icon_reset_count = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_RESET_COUNT);
  drawing_data.icon_direction = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_DIRECTION);
  drawing_data.play_icon = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_PLAY_ICON);
  // load minus (reverse direction) icons
  drawing_data.icon_minus_1hr = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_1HR);
  drawing_data.icon_minus_20min = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_20MIN);
  drawing_data.icon_minus_5min = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_5MIN);
  drawing_data.icon_minus_1min = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_1MIN);
  drawing_data.icon_plus_60sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_PLUS_60SEC);
  drawing_data.icon_minus_60sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_60SEC);
  drawing_data.icon_minus_20sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_20SEC);
  drawing_data.icon_minus_5sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_5SEC);
  drawing_data.icon_minus_1sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_MINUS_1SEC);
  drawing_data.icon_edit_min = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_EDIT_MIN);
  drawing_data.icon_edit_sec = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_ICON_EDIT_SEC);
#endif  // BUTTON_ICONS_FEATURE
#ifdef PBL_MICROPHONE
  drawing_data.no_phone_icon = gbitmap_create_with_resource(RESOURCE_ID_IMAGE_NO_PHONE);
#endif
  // set animation update callback
  animation_register_update_callback(&prv_animation_update_callback);
}

// Destroy the singleton drawing data
void drawing_terminate(void) {
#if BUTTON_ICONS_FEATURE
  gbitmap_destroy(drawing_data.reset_icon);
  gbitmap_destroy(drawing_data.pause_icon);
  gbitmap_destroy(drawing_data.silence_icon);
  gbitmap_destroy(drawing_data.snooze_icon);
  gbitmap_destroy(drawing_data.icon_plus_1hr);
  gbitmap_destroy(drawing_data.icon_plus_20min);
  gbitmap_destroy(drawing_data.icon_plus_5min);
  gbitmap_destroy(drawing_data.icon_plus_1min);
  gbitmap_destroy(drawing_data.icon_plus_30sec);
  gbitmap_destroy(drawing_data.icon_plus_20sec);
  gbitmap_destroy(drawing_data.icon_plus_5sec);
  gbitmap_destroy(drawing_data.icon_plus_1sec);
  gbitmap_destroy(drawing_data.icon_reset);
  gbitmap_destroy(drawing_data.icon_quit);
  gbitmap_destroy(drawing_data.icon_edit);
  gbitmap_destroy(drawing_data.icon_to_bg);
  gbitmap_destroy(drawing_data.icon_details);
  gbitmap_destroy(drawing_data.icon_repeat_enable);
  gbitmap_destroy(drawing_data.icon_plus_20_rep);
  gbitmap_destroy(drawing_data.icon_plus_5_rep);
  gbitmap_destroy(drawing_data.icon_plus_1_rep);
  gbitmap_destroy(drawing_data.icon_reset_count);
  gbitmap_destroy(drawing_data.icon_direction);
  gbitmap_destroy(drawing_data.play_icon);
  gbitmap_destroy(drawing_data.icon_minus_1hr);
  gbitmap_destroy(drawing_data.icon_minus_20min);
  gbitmap_destroy(drawing_data.icon_minus_5min);
  gbitmap_destroy(drawing_data.icon_minus_1min);
  gbitmap_destroy(drawing_data.icon_plus_60sec);
  gbitmap_destroy(drawing_data.icon_minus_60sec);
  gbitmap_destroy(drawing_data.icon_minus_20sec);
  gbitmap_destroy(drawing_data.icon_minus_5sec);
  gbitmap_destroy(drawing_data.icon_minus_1sec);
  gbitmap_destroy(drawing_data.icon_edit_min);
  gbitmap_destroy(drawing_data.icon_edit_sec);
#endif  // BUTTON_ICONS_FEATURE
#ifdef PBL_MICROPHONE
  gbitmap_destroy(drawing_data.no_phone_icon);
#endif
  animation_stop_all();
}
