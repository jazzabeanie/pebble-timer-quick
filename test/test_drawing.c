#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>
#include <cmocka.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h> // For abs

// Include test/pebble.h
#include "pebble.h"

// Define macros expected by drawing.c
#define GRect(x, y, w, h) ((GRect){{(x), (y)}, {(w), (h)}})
#define GSize(w, h) ((GSize){(w), (h)})
#define GPoint(x, y) ((GPoint){(x), (y)})

// Define missing types/enums that are used in drawing.c
typedef enum {
  GColorBlack,
  GColorWhite,
  GColorMintGreen,
  GColorGreen,
  GColorDarkGray,
  GColorLightGray,
} GColor;

#define PBL_IF_COLOR_ELSE(if_true, if_false) (if_true)

typedef enum {
  GCornerNone,
} GCornerMask;

typedef enum {
  GCompOpSet,
} GCompOp;

typedef enum {
  GOvalScaleModeFillCircle,
} GOvalScaleMode;

typedef struct GBitmap GBitmap; // Opaque

// FONT keys as strings
#define FONT_KEY_GOTHIC_18_BOLD "FONT_KEY_GOTHIC_18_BOLD"
#define FONT_KEY_GOTHIC_24_BOLD "FONT_KEY_GOTHIC_24_BOLD"
#define FONT_KEY_GOTHIC_28_BOLD "FONT_KEY_GOTHIC_28_BOLD"

typedef enum {
    GTextOverflowModeFill,
    GTextOverflowModeTrailingEllipsis,
    GTextOverflowModeWordWrap,
} GTextOverflowMode;

typedef enum {
    GTextAlignmentCenter,
    GTextAlignmentRight,
} GTextAlignment;

typedef struct GFont GFont; // Opaque

typedef struct GEdgeInsets {
    int16_t top;
    int16_t right;
    int16_t bottom;
    int16_t left;
} GEdgeInsets;

#define GEdgeInsets1(i) ((GEdgeInsets){.top = i, .right = i, .bottom = i, .left = i})

typedef int32_t int32_t;
#define TRIG_MAX_RATIO 0xffff
#define TRIG_MAX_ANGLE 0x10000

// Defines from main.h/drawing.c that might be needed if not present
#define MSEC_IN_SEC 1000
#define MSEC_IN_MIN (60 * MSEC_IN_SEC)

// Resource IDs (dummy)
#define RESOURCE_ID_IMAGE_REPEAT_ICON 1
#define RESOURCE_ID_IMAGE_PAUSE_ICON 2
#define RESOURCE_ID_IMAGE_SILENCE_ICON 3
#define RESOURCE_ID_IMAGE_SNOOZE_ICON 4
#define RESOURCE_ID_IMAGE_ICON_PLUS_1HR 5
#define RESOURCE_ID_IMAGE_ICON_PLUS_20MIN 6
#define RESOURCE_ID_IMAGE_ICON_PLUS_5MIN 7
#define RESOURCE_ID_IMAGE_ICON_PLUS_1MIN 8
#define RESOURCE_ID_IMAGE_ICON_PLUS_30SEC 9
#define RESOURCE_ID_IMAGE_ICON_PLUS_20SEC 10
#define RESOURCE_ID_IMAGE_ICON_PLUS_5SEC 11
#define RESOURCE_ID_IMAGE_ICON_PLUS_1SEC 12
#define RESOURCE_ID_IMAGE_ICON_RESET 13
#define RESOURCE_ID_IMAGE_ICON_QUIT 14
#define RESOURCE_ID_IMAGE_ICON_EDIT 15
#define RESOURCE_ID_IMAGE_ICON_TO_BG 16
#define RESOURCE_ID_IMAGE_ICON_DETAILS 17
#define RESOURCE_ID_IMAGE_ICON_REPEAT_ENABLE 18
#define RESOURCE_ID_IMAGE_ICON_PLUS_20_REP 19
#define RESOURCE_ID_IMAGE_ICON_PLUS_5_REP 20
#define RESOURCE_ID_IMAGE_ICON_PLUS_1_REP 21
#define RESOURCE_ID_IMAGE_ICON_RESET_COUNT 22
#define RESOURCE_ID_IMAGE_ICON_DIRECTION 23
#define RESOURCE_ID_IMAGE_PLAY_ICON 24
#define RESOURCE_ID_IMAGE_ICON_MINUS_1HR 25
#define RESOURCE_ID_IMAGE_ICON_MINUS_20MIN 26
#define RESOURCE_ID_IMAGE_ICON_MINUS_5MIN 27
#define RESOURCE_ID_IMAGE_ICON_MINUS_1MIN 28
#define RESOURCE_ID_IMAGE_ICON_PLUS_60SEC 29
#define RESOURCE_ID_IMAGE_ICON_MINUS_60SEC 30
#define RESOURCE_ID_IMAGE_ICON_MINUS_20SEC 31
#define RESOURCE_ID_IMAGE_ICON_MINUS_5SEC 32
#define RESOURCE_ID_IMAGE_ICON_MINUS_1SEC 33
#define RESOURCE_ID_IMAGE_ICON_EDIT_MIN 34
#define RESOURCE_ID_IMAGE_ICON_EDIT_SEC 35

// Globals
GSize GSizeZero = {0,0};
GRect GRectZero = {{0,0},{0,0}};

// External variables
#include "../src/main.h" // For ControlMode
#include "../src/timer.h" // For Timer struct and extern
// Note: drawing.c includes main.h and timer.h too.
// We include them here so we can define mocks that use types from them.

// Backing storage for the timer_data macro, which expands to
// timer_slots[timer_get_active_slot()] (see timer.h). The active slot is fixed
// at 0 for drawing unit tests.
Timer timer_slots[MAX_TIMERS];
uint8_t timer_count = 0;
uint8_t timer_get_active_slot(void) { return 0; }
void timer_set_active_slot(uint8_t index) { (void)index; }

// Include animation headers for InterpolationCurve
#include "../src/interpolation.h"
#include "../src/animation.h"

// Mocks for main.c
ControlMode mock_control_mode = ControlModeNew;
bool mock_editing_existing = false;
bool mock_interaction_active = false;
bool mock_last_interaction_down = false;
uint64_t mock_last_interaction_time = 0;
bool mock_reverse_direction = false;

ControlMode main_get_control_mode(void) { return mock_control_mode; }
bool main_is_editing_existing_timer(void) { return mock_editing_existing; }
bool main_is_interaction_active(void) { return mock_interaction_active; }
bool main_is_last_interaction_down(void) { return mock_last_interaction_down; }
uint64_t main_get_last_interaction_time(void) { return mock_last_interaction_time; }
bool main_is_reverse_direction(void) { return mock_reverse_direction; }

// Mocks for timer.c (settable so tests can drive the display)
uint16_t mock_hr = 0, mock_min = 0, mock_sec = 0, mock_ms = 0;
int64_t mock_value_ms = 0;
int64_t mock_length_ms = 0;
bool mock_is_vibrating = false;
bool mock_is_chrono = false;
bool mock_is_paused = true;

// The slot state the draw path saw at its last read of the time parts (the
// display freeze shows the slot as paused for the length of one draw call)
bool g_seen_paused = false;
int64_t g_seen_start_ms = 0;

void timer_get_time_parts(uint16_t *hr, uint16_t *min, uint16_t *sec) {
  *hr = mock_hr; *min = mock_min; *sec = mock_sec;
  g_seen_paused = timer_slots[0].is_paused;
  g_seen_start_ms = timer_slots[0].start_ms;
}
uint16_t timer_get_ms_part(void) { return mock_ms; }
int64_t timer_get_value_ms(void) { return mock_value_ms; }
int64_t timer_get_length_ms(void) { return mock_length_ms; }
bool timer_is_vibrating(void) { return mock_is_vibrating; }
bool timer_is_chrono(void) { return mock_is_chrono; }
bool timer_is_paused(void) { return mock_is_paused; }

// Mocks for text_render.h
// Note: drawing.c includes text_render.h, so we must match types.
// We can define stubs.
#include "../src/text_render.h"
uint16_t text_render_get_max_font_size(char *text, GRect bounds) { return 10; }
GRect text_render_get_content_bounds(char *text, uint16_t font_size) { return (GRect){{0,0},{10,10}}; }

// Capture the concatenated main-text fields so tests can assert the rendered string.
char g_rendered_main_text[64];
void text_render_draw_scalable_text(GContext *ctx, char *text, GRect bounds) {
    strncat(g_rendered_main_text, text,
            sizeof(g_rendered_main_text) - strlen(g_rendered_main_text) - 1);
}

// Mocks for animation.h
// We must match signatures in animation.h
// Count the animations that are live for each value, to check that a caller
// does not pile them up (each one holds heap until it ends).
#define MAX_ANIMATED_VALUES 16
static void *g_animated_value[MAX_ANIMATED_VALUES];
static int g_animation_live[MAX_ANIMATED_VALUES];
static int g_animation_max_live = 0;
static int prv_animated_index(void *ptr) {
    for (int i = 0; i < MAX_ANIMATED_VALUES; i++) {
        if (g_animated_value[i] == ptr || g_animated_value[i] == NULL) {
            g_animated_value[i] = ptr;
            return i;
        }
    }
    return 0;
}
static void reset_animation_counts(void) {
    memset(g_animated_value, 0, sizeof(g_animated_value));
    memset(g_animation_live, 0, sizeof(g_animation_live));
    g_animation_max_live = 0;
}
void animation_grect_start(GRect *ptr, GRect to, uint32_t duration, uint32_t delay, InterpolationCurve interpolation) {
    int i = prv_animated_index(ptr);
    g_animation_live[i]++;
    if (g_animation_live[i] > g_animation_max_live) {
        g_animation_max_live = g_animation_live[i];
    }
}
void animation_stop(void *ptr) {
    int i = prv_animated_index(ptr);
    if (g_animation_live[i] > 0) {
        g_animation_live[i]--;
    }
}
void animation_int32_start(int32_t *ptr, int32_t to, uint32_t duration, uint32_t delay, InterpolationCurve interpolation) {}
void animation_register_update_callback(void *callback) {}
void animation_stop_all(void) {}

// Mocks for Pebble Graphics
// Track the current text color and capture the color used for the repeat
// counter (text formatted as "<n>x", e.g. "6x").
GColor g_current_text_color;
GColor g_repeat_text_color;
bool g_repeat_drawn = false;
void graphics_draw_text(GContext *ctx, const char *text, GFont const *font, GRect box, GTextOverflowMode overflow_mode, GTextAlignment alignment, void *layout) {
    size_t len = text ? strlen(text) : 0;
    if (len >= 2 && text[len - 1] == 'x') {
        g_repeat_drawn = true;
        g_repeat_text_color = g_current_text_color;
    }
}
GFont *fonts_get_system_font(const char *font_key) { return NULL; }
void graphics_context_set_fill_color(GContext *ctx, GColor color) {}
void graphics_fill_radial(GContext *ctx, GRect rect, GOvalScaleMode mode, uint16_t inset_thickness, int32_t angle_start, int32_t angle_end) {}
void graphics_fill_rect(GContext *ctx, GRect rect, uint16_t corner_radius, GCornerMask corner_mask) {}
void graphics_fill_rect_grey(GContext *ctx, GRect rect) {}
void graphics_fill_circle(GContext *ctx, GPoint p, uint16_t radius) {}
void graphics_context_set_stroke_color(GContext *ctx, GColor color) {}
void graphics_context_set_text_color(GContext *ctx, GColor color) { g_current_text_color = color; }
void graphics_context_set_compositing_mode(GContext *ctx, GCompOp mode) {}
GRect layer_get_bounds(Layer *layer) { return (GRect){{0,0},{144,168}}; }
void layer_mark_dirty(Layer *layer) {}

// We need to track bitmap draws
#define MAX_DRAWS 20
typedef struct {
    GBitmap *bitmap;
    GRect rect;
} DrawCall;
DrawCall draw_calls[MAX_DRAWS];
int draw_call_count = 0;

void graphics_draw_bitmap_in_rect(GContext *ctx, const GBitmap *bitmap, GRect rect) {
    if (draw_call_count < MAX_DRAWS) {
        draw_calls[draw_call_count].bitmap = (GBitmap*)bitmap;
        draw_calls[draw_call_count].rect = rect;
        draw_call_count++;
    }
}

bool was_bitmap_drawn(uint32_t resource_id) {
    for (int i=0; i<draw_call_count; i++) {
        if ((uintptr_t)draw_calls[i].bitmap == resource_id) {
            return true;
        }
    }
    return false;
}

int g_bitmap_load_count = 0;
GBitmap* gbitmap_create_with_resource(uint32_t resource_id) {
    g_bitmap_load_count++;
    return (GBitmap*)(uintptr_t)resource_id; // Return resource ID as pointer for easy check
}
void gbitmap_destroy(GBitmap *bitmap) {}

// Math
int32_t sin_lookup(int32_t angle) { return TRIG_MAX_RATIO; }
int32_t atan2_lookup(int16_t y, int16_t x) { return 0; }
uint64_t mock_epoch = 0;
uint64_t epoch(void) { return mock_epoch; }

GPoint grect_center_point(const GRect *rect) { return (GPoint){0,0}; }
GRect grect_inset(GRect rect, GEdgeInsets insets) { return rect; }
bool clock_is_24h_style(void) { return true; }

// Mocks for settings.c (icon visibility toggles; values don't affect main text)
bool settings_get_show_increment_icons(void) { return true; }
bool settings_get_show_direction_icon(void) { return true; }
bool settings_get_show_quit_icon(void) { return true; }
bool settings_get_show_to_bg_icon(void) { return true; }
bool settings_get_show_edit_icon(void) { return true; }
bool settings_get_show_play_pause_icon(void) { return true; }
bool settings_get_show_details_icon(void) { return true; }
bool settings_get_show_repeat_enable_icon(void) { return true; }
bool settings_get_show_alarm_reset_icon(void) { return true; }
bool settings_get_show_silence_icon(void) { return true; }
bool settings_get_show_snooze_icon(void) { return true; }
bool settings_get_swap_back_and_select_long(void) { return false; }
bool settings_get_multiple_timers_enabled(void) { return false; }
bool settings_get_voice_naming_enabled(void) { return false; }
static bool mock_lap_enabled = false;
bool settings_get_lap_stopwatch_enabled(void) { return mock_lap_enabled; }

// No warning overlay active in drawing unit tests
const char *main_get_warning_message(void) { return NULL; }

// Include source file
#include "../src/drawing.c"

// Tests
static void test_icon_overlap(void **state) {
    // Setup
    mock_control_mode = ControlModeNew;
    timer_data.is_repeating = true;
    timer_data.repeat_count = 2; // > 1 implies showing counter

    // Initialize drawing (loads icons)
    drawing_initialize((Layer*)1);

    // Reset call count
    draw_call_count = 0;

    // Render
    drawing_render((Layer*)1, (GContext*)1);

    // Check if 20min icon was drawn (Resource ID 6)
    // We expect it NOT to be drawn after the fix
    assert_false(was_bitmap_drawn(RESOURCE_ID_IMAGE_ICON_PLUS_20MIN));

    // Cleanup
    drawing_terminate();
}

// Render the main text once with the current mock state and return the
// concatenated string that was drawn.
static const char *render_main_text(void) {
    g_rendered_main_text[0] = '\0';
    draw_call_count = 0;
    drawing_initialize((Layer*)1);
    drawing_render((Layer*)1, (GContext*)1);
    drawing_terminate();
    return g_rendered_main_text;
}

// Reset all mocks to a neutral baseline before each millisecond-display test.
static void reset_ms_mocks(void) {
    mock_control_mode = ControlModeCounting;
    mock_editing_existing = false;
    mock_interaction_active = false;
    mock_last_interaction_down = false;
    mock_reverse_direction = false;
    mock_hr = mock_min = mock_sec = mock_ms = 0;
    mock_value_ms = 0;
    mock_length_ms = 0;
    mock_is_vibrating = false;
    mock_is_chrono = false;
    mock_is_paused = true;
    mock_epoch = 0;
    mock_last_interaction_time = 0;
    mock_lap_enabled = false;
}

// 1.1: paused chrono under one hour shows milliseconds as M:SS.mmm
static void test_paused_chrono_under_hour_shows_ms(void **state) {
    reset_ms_mocks();
    mock_is_chrono = true;
    mock_is_paused = true;
    mock_hr = 0; mock_min = 1; mock_sec = 23; mock_ms = 456;
    mock_value_ms = (1 * 60 + 23) * 1000 + 456;

    assert_string_equal(render_main_text(), "1:23.456");
}

// 1.1: millisecond component is zero-padded to three digits
static void test_paused_chrono_ms_zero_padded(void **state) {
    reset_ms_mocks();
    mock_is_chrono = true;
    mock_is_paused = true;
    mock_hr = 0; mock_min = 0; mock_sec = 5; mock_ms = 7;
    mock_value_ms = 5 * 1000 + 7;

    assert_string_equal(render_main_text(), "0:05.007");
}

// 1.2: paused chrono at one hour or more hides milliseconds.
// Asserts the absence of a millisecond group (no '.') so it holds both before
// and after implementation. (The seconds field itself may be power-degraded by
// REDUCE_SCREEN_UPDATES for large values; that is orthogonal to the ms gate.)
static void test_paused_chrono_over_hour_hides_ms(void **state) {
    reset_ms_mocks();
    mock_is_chrono = true;
    mock_is_paused = true;
    mock_hr = 1; mock_min = 2; mock_sec = 3; mock_ms = 456;
    mock_value_ms = (1 * 3600 + 2 * 60 + 3) * 1000 + 456;

    const char *rendered = render_main_text();
    // Hours portion is present...
    assert_non_null(strstr(rendered, "1:02:"));
    // ...but no millisecond group is shown.
    assert_null(strchr(rendered, '.'));
}

// An expired countdown counts up its overtime with a "+" in front, so it
// does not look like a stopwatch
static void test_overtime_countdown_shows_plus(void **state) {
    reset_ms_mocks();
    mock_is_chrono = true;
    mock_is_paused = false;
    mock_length_ms = 5 * 60 * 1000;
    mock_min = 0; mock_sec = 12;
    mock_value_ms = 12 * 1000;

    assert_string_equal(render_main_text(), "+0:12");
}

// A paused overtime countdown keeps the "+" (with its milliseconds)
static void test_paused_overtime_countdown_shows_plus(void **state) {
    reset_ms_mocks();
    mock_is_chrono = true;
    mock_is_paused = true;
    mock_length_ms = 5 * 60 * 1000;
    mock_min = 1; mock_sec = 2; mock_ms = 30;
    mock_value_ms = 62 * 1000 + 30;

    assert_string_equal(render_main_text(), "+1:02.030");
}

// A stopwatch (length 0) has no "+"
static void test_stopwatch_shows_no_plus(void **state) {
    reset_ms_mocks();
    mock_is_chrono = true;
    mock_is_paused = false;
    mock_length_ms = 0;
    mock_min = 0; mock_sec = 12;
    mock_value_ms = 12 * 1000;

    assert_string_equal(render_main_text(), "0:12");
}

// A countdown with time left has no "+"
static void test_countdown_shows_no_plus(void **state) {
    reset_ms_mocks();
    mock_is_chrono = false;
    mock_is_paused = false;
    mock_length_ms = 5 * 60 * 1000;
    mock_min = 4; mock_sec = 48;
    mock_value_ms = (4 * 60 + 48) * 1000;

    assert_null(strchr(render_main_text(), '+'));
}

#if LAP_FEATURE
// With Lap Stopwatch on, an expired countdown's header still shows its
// original length, not the lap total
static void test_overtime_header_shows_length_with_laps_on(void **state) {
    reset_ms_mocks();
    mock_lap_enabled = true;
    mock_is_chrono = true;
    mock_is_paused = false;
    mock_length_ms = 5 * 60 * 1000;
    mock_value_ms = 12 * 1000;
    char hdr[24];
    prv_format_header_text(hdr, sizeof(hdr));
    assert_string_equal(hdr, "05:00-->");
}

// With Lap Stopwatch on, a stopwatch's header shows the total
static void test_stopwatch_header_shows_total_with_laps_on(void **state) {
    reset_ms_mocks();
    mock_lap_enabled = true;
    mock_is_chrono = true;
    mock_is_paused = false;
    mock_length_ms = 0;
    mock_value_ms = 12 * 1000;
    char hdr[24];
    prv_format_header_text(hdr, sizeof(hdr));
    assert_string_equal(hdr, "-->00:12");
}
#endif

// The repeat counter ("<n>x") must be drawn in black to match the other
// (black) icons on color displays (PBL_IF_COLOR_ELSE resolves to the color
// branch in this unit build).
static void test_repeat_counter_drawn_black(void **state) {
    reset_ms_mocks();
    mock_control_mode = ControlModeCounting;
    mock_is_chrono = false;
    timer_slots[0].is_repeating = true;
    timer_slots[0].repeat_count = 6;  // > 1 so the counter is shown

    g_repeat_drawn = false;
    drawing_initialize((Layer*)1);
    drawing_render((Layer*)1, (GContext*)1);
    drawing_terminate();

    assert_true(g_repeat_drawn);
    assert_int_equal(g_repeat_text_color, GColorBlack);
}

// #1: prv_is_repeat_counter_visible centralizes the repeat-counter visibility
// rule that was duplicated in prv_draw_action_icons (to hide overlapping icons)
// and prv_render_internal (to draw the counter). The two copies must agree, so
// the shared predicate is exercised directly here.

// Never visible when the timer is not repeating, regardless of count.
static void test_repeat_counter_hidden_when_not_repeating(void **state) {
    reset_ms_mocks();
    timer_data.is_repeating = false;
    timer_data.repeat_count = 5;
    mock_control_mode = ControlModeCounting;
    assert_false(prv_is_repeat_counter_visible());
}

// Counting mode: visible only when more than one repeat remains.
static void test_repeat_counter_visible_counting_multiple(void **state) {
    reset_ms_mocks();
    timer_data.is_repeating = true;
    timer_data.repeat_count = 2;
    mock_control_mode = ControlModeCounting;
    assert_true(prv_is_repeat_counter_visible());
}

static void test_repeat_counter_hidden_counting_single(void **state) {
    reset_ms_mocks();
    timer_data.is_repeating = true;
    timer_data.repeat_count = 1;
    mock_control_mode = ControlModeCounting;
    assert_false(prv_is_repeat_counter_visible());
}

// EditRepeat mode: the counter flashes on a 1s cycle regardless of count.
// delta = epoch() - last_interaction is the time since the last press; it is
// visible for the first 500ms of each second and hidden for the rest.
static void test_repeat_counter_flash_on_phase_in_edit_repeat(void **state) {
    reset_ms_mocks();
    timer_data.is_repeating = true;
    timer_data.repeat_count = 0;
    mock_control_mode = ControlModeEditRepeat;
    mock_last_interaction_time = 10000;
    mock_epoch = 10200;  // 200ms since interaction -> on phase
    assert_true(prv_is_repeat_counter_visible());
}

static void test_repeat_counter_flash_off_phase_in_edit_repeat(void **state) {
    reset_ms_mocks();
    timer_data.is_repeating = true;
    timer_data.repeat_count = 0;
    mock_control_mode = ControlModeEditRepeat;
    mock_last_interaction_time = 10000;
    mock_epoch = 10700;  // 700ms since interaction -> off phase
    assert_false(prv_is_repeat_counter_visible());
}

// The button hint icons are not in the aplite build (BUTTON_ICONS_FEATURE)
#if !defined(BUTTON_ICONS_FEATURE) || BUTTON_ICONS_FEATURE
// #2: prv_draw_action_icons is split into per-mode helpers, each independently
// testable. EditRepeat draws the reset-count and +5-rep icons.
static void test_draw_edit_repeat_icons(void **state) {
    reset_ms_mocks();
    mock_control_mode = ControlModeEditRepeat;
    drawing_initialize((Layer*)1);
    draw_call_count = 0;
    IconPositions pos = prv_compute_icon_positions((GRect){{0,0},{144,168}});
    prv_draw_edit_repeat_icons((GContext*)1, &pos);
    drawing_terminate();

    assert_true(was_bitmap_drawn(RESOURCE_ID_IMAGE_ICON_RESET_COUNT));
    assert_true(was_bitmap_drawn(RESOURCE_ID_IMAGE_ICON_PLUS_5_REP));
}

// Counting mode draws the to-background and details icons; the edit icon shows
// only while the repeat counter is hidden.
static void test_draw_counting_icons(void **state) {
    reset_ms_mocks();
    mock_control_mode = ControlModeCounting;
    drawing_initialize((Layer*)1);
    draw_call_count = 0;
    IconPositions pos = prv_compute_icon_positions((GRect){{0,0},{144,168}});
    // is_paused, is_chrono, repeat_counter_visible
    prv_draw_counting_icons((GContext*)1, &pos, true, false, false);
    drawing_terminate();

    assert_true(was_bitmap_drawn(RESOURCE_ID_IMAGE_ICON_TO_BG));
    assert_true(was_bitmap_drawn(RESOURCE_ID_IMAGE_ICON_DETAILS));
    assert_true(was_bitmap_drawn(RESOURCE_ID_IMAGE_ICON_EDIT));
}
#endif

// A new text layout must replace the running text animations, not add to
// them: on aplite a few layouts in quick succession used up the whole heap.
static void test_text_layout_change_does_not_pile_up_animations(void **state) {
    reset_ms_mocks();
    reset_animation_counts();
    mock_is_chrono = true;
    mock_is_paused = false;
    mock_length_ms = 600000;  // the progress ring divides by the length
    drawing_initialize((Layer*)1);
    for (int i = 0; i < 5; i++) {
        // Each value has a different number of digits, so the layout changes
        mock_hr = (i % 2) ? 12 : 0;
        mock_min = 3 + i;
        mock_sec = 10 + i;
        mock_value_ms = ((int64_t)mock_hr * 3600 + mock_min * 60 + mock_sec) * 1000;
        drawing_update();
    }
    drawing_terminate();
    assert_true(g_animation_max_live >= 1);
    assert_int_equal(g_animation_max_live, 1);
}

#if LAP_FEATURE
// Display freeze: for the length of each draw call the running active slot is
// shown as paused at the freeze time, and it is put back before the call returns
static void test_freeze_shows_running_slot_paused_at_freeze_time(void **state) {
    reset_ms_mocks();
    mock_is_chrono = true;
    mock_is_paused = false;
    mock_length_ms = 600000;
    memset(&timer_slots[0], 0, sizeof(timer_slots[0]));
    timer_slots[0].is_paused = false;
    timer_slots[0].start_ms = 1000;       // started at epoch 1000
    drawing_initialize((Layer*)1);

    drawing_set_freeze_ms(6000);
    g_seen_paused = false;
    drawing_update();
    assert_true(g_seen_paused);
    assert_int_equal(g_seen_start_ms, 5000);
    assert_false(timer_slots[0].is_paused);
    assert_int_equal(timer_slots[0].start_ms, 1000);

    g_seen_paused = false;
    drawing_render((Layer*)1, (GContext*)1);
    assert_true(g_seen_paused);
    assert_int_equal(g_seen_start_ms, 5000);
    assert_false(timer_slots[0].is_paused);
    assert_int_equal(timer_slots[0].start_ms, 1000);

    // Cleared: the slot is drawn as it is
    drawing_clear_freeze();
    drawing_update();
    assert_false(g_seen_paused);
    assert_int_equal(g_seen_start_ms, 1000);

    // A paused slot is never changed by a freeze
    timer_slots[0].is_paused = true;
    timer_slots[0].start_ms = 4000;
    drawing_set_freeze_ms(6000);
    drawing_update();
    assert_int_equal(g_seen_start_ms, 4000);
    assert_int_equal(timer_slots[0].start_ms, 4000);
    drawing_clear_freeze();
    drawing_terminate();
    memset(&timer_slots[0], 0, sizeof(timer_slots[0]));
}

#if BUTTON_ICONS_FEATURE
// The frozen frame keeps the icons of a running stopwatch (the pause icon),
// though the slot reads as paused during the draw call
static void test_freeze_keeps_running_icons(void **state) {
    reset_ms_mocks();
    mock_control_mode = ControlModeCounting;
    mock_is_chrono = true;
    mock_is_paused = true;                // what the frozen slot reads as
    mock_length_ms = 600000;
    memset(&timer_slots[0], 0, sizeof(timer_slots[0]));
    timer_slots[0].start_ms = 1000;
    drawing_initialize((Layer*)1);
    drawing_set_freeze_ms(6000);
    draw_call_count = 0;
    drawing_render((Layer*)1, (GContext*)1);
    drawing_clear_freeze();
    drawing_terminate();

    assert_true(was_bitmap_drawn(RESOURCE_ID_IMAGE_PAUSE_ICON));
    assert_false(was_bitmap_drawn(RESOURCE_ID_IMAGE_PLAY_ICON));
}
#endif
#endif  // LAP_FEATURE

#ifdef PBL_PLATFORM_APLITE
// Aplite has no button hint icons: its heap cannot hold them, and the space is
// needed for the alarm-delivery code. Nothing is loaded and nothing is drawn,
// in every mode and during an alarm.
static void test_aplite_loads_and_draws_no_icons(void **state) {
    static const ControlMode modes[] = {
        ControlModeNew, ControlModeEditHr, ControlModeEditMin, ControlModeEditSec,
        ControlModeCounting, ControlModeEditRepeat,
    };
    for (int vibrating = 0; vibrating <= 1; vibrating++) {
        for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
            reset_ms_mocks();
            mock_control_mode = modes[i];
            mock_is_vibrating = vibrating;
            mock_is_paused = false;
            mock_length_ms = 600000;
            g_bitmap_load_count = 0;
            draw_call_count = 0;
            drawing_initialize((Layer*)1);
            drawing_render((Layer*)1, (GContext*)1);
            drawing_terminate();
            assert_int_equal(g_bitmap_load_count, 0);
            assert_int_equal(draw_call_count, 0);
        }
    }
}
#endif

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_text_layout_change_does_not_pile_up_animations),
        cmocka_unit_test(test_overtime_countdown_shows_plus),
        cmocka_unit_test(test_paused_overtime_countdown_shows_plus),
        cmocka_unit_test(test_stopwatch_shows_no_plus),
        cmocka_unit_test(test_countdown_shows_no_plus),
#if LAP_FEATURE
        cmocka_unit_test(test_overtime_header_shows_length_with_laps_on),
        cmocka_unit_test(test_stopwatch_header_shows_total_with_laps_on),
#endif
#if LAP_FEATURE
        cmocka_unit_test(test_freeze_shows_running_slot_paused_at_freeze_time),
#if BUTTON_ICONS_FEATURE
        cmocka_unit_test(test_freeze_keeps_running_icons),
#endif
#endif
#ifdef PBL_PLATFORM_APLITE
        cmocka_unit_test(test_aplite_loads_and_draws_no_icons),
#endif
#if !defined(BUTTON_ICONS_FEATURE) || BUTTON_ICONS_FEATURE
        cmocka_unit_test(test_draw_edit_repeat_icons),
        cmocka_unit_test(test_draw_counting_icons),
#endif
        cmocka_unit_test(test_repeat_counter_hidden_when_not_repeating),
        cmocka_unit_test(test_repeat_counter_visible_counting_multiple),
        cmocka_unit_test(test_repeat_counter_hidden_counting_single),
        cmocka_unit_test(test_repeat_counter_flash_on_phase_in_edit_repeat),
        cmocka_unit_test(test_repeat_counter_flash_off_phase_in_edit_repeat),
        cmocka_unit_test(test_icon_overlap),
        cmocka_unit_test(test_paused_chrono_under_hour_shows_ms),
        cmocka_unit_test(test_paused_chrono_ms_zero_padded),
        cmocka_unit_test(test_paused_chrono_over_hour_hides_ms),
        cmocka_unit_test(test_repeat_counter_drawn_black),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
