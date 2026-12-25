# Makefile for running tests without Pebble SDK
# Usage: make test

CC = gcc
CFLAGS = -Wall -g

# Paths
PROJECT_ROOT = ..
SRC_DIR = $(PROJECT_ROOT)/src
TEST_DIR = .
CMOCKA_DIR = $(PROJECT_ROOT)/vendor/cmocka_install

# Include paths
INCLUDES = -I$(TEST_DIR) -I$(SRC_DIR) -I$(CMOCKA_DIR)/include

# Library paths and libs
LDFLAGS = -L$(CMOCKA_DIR)/lib -Wl,-rpath,$(CMOCKA_DIR)/lib
LIBS = -lcmocka

# Source files
TEST_TIMER_SRCS = test_timer.c
TIMER_SRCS = $(SRC_DIR)/timer.c
MNEMONIC_SRCS = $(SRC_DIR)/mnemonic.c
TEST_MAIN_SRCS = test_main_logic.c
TEST_DRAWING_SRCS = test_drawing.c
TEST_TIMER_MULTI_SRCS = test_timer_multi.c
TEST_MNEMONIC_SRCS = test_mnemonic.c
TEST_EPOCH_SRCS = test_epoch.c
TEST_TIMER_APLITE_SRCS = test_timer_aplite.c
TEST_ANIMATION_SRCS = test_animation.c
TEST_SETTINGS_SRCS = test_settings.c
TEST_PLUGIN_SYNC_SRCS = test_plugin_sync.c

# Output
TEST_TIMER_BIN = run_test_timer
TEST_MAIN_BIN = run_test_main
TEST_DRAWING_BIN = run_test_drawing
TEST_TIMER_MULTI_BIN = run_test_timer_multi
TEST_MNEMONIC_BIN = run_test_mnemonic
TEST_EPOCH_BIN = run_test_epoch
TEST_TIMER_APLITE_BIN = run_test_timer_aplite
TEST_ANIMATION_BIN = run_test_animation
TEST_DRAWING_APLITE_BIN = run_test_drawing_aplite
TEST_SETTINGS_BIN = run_test_settings
TEST_PLUGIN_SYNC_BIN = run_test_plugin_sync

.PHONY: all test test_timer test_main test_drawing test_timer_multi test_mnemonic test_epoch test_timer_aplite test_animation test_drawing_aplite test_settings test_plugin_sync test_js clean

all: $(TEST_TIMER_BIN) $(TEST_MAIN_BIN) $(TEST_DRAWING_BIN) $(TEST_TIMER_MULTI_BIN) $(TEST_MNEMONIC_BIN) $(TEST_EPOCH_BIN) $(TEST_TIMER_APLITE_BIN) $(TEST_ANIMATION_BIN) $(TEST_DRAWING_APLITE_BIN) $(TEST_SETTINGS_BIN) $(TEST_PLUGIN_SYNC_BIN)

$(TEST_TIMER_BIN): $(TEST_TIMER_SRCS) $(TIMER_SRCS) $(MNEMONIC_SRCS)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@ $(LDFLAGS) $(LIBS)

# main.c is #included by test_main_logic.c, so it is a prerequisite (rebuild
# when it changes) but must NOT be passed to gcc as a separate source.
# PBL_MICROPHONE is defined so the voice-rename path (dictation callback and
# its vibration feedback) is compiled in and can be tested; on real builds the
# SDK defines it for microphone-capable platforms only.
$(TEST_MAIN_BIN): $(TEST_MAIN_SRCS) $(SRC_DIR)/main.c $(SRC_DIR)/main.h $(TIMER_SRCS) $(MNEMONIC_SRCS)
	$(CC) $(CFLAGS) -DPBL_MICROPHONE $(INCLUDES) $(TEST_MAIN_SRCS) $(TIMER_SRCS) $(MNEMONIC_SRCS) -o $@ $(LDFLAGS) $(LIBS)

# drawing.c is #included by the test, so it is a dependency but must NOT be
# passed to gcc as a separate source (only compile $(TEST_DRAWING_SRCS)).
$(TEST_DRAWING_BIN): $(TEST_DRAWING_SRCS) $(SRC_DIR)/drawing.c
	$(CC) $(CFLAGS) $(INCLUDES) $(TEST_DRAWING_SRCS) -o $@ $(LDFLAGS) $(LIBS)

$(TEST_TIMER_MULTI_BIN): $(TEST_TIMER_MULTI_SRCS) $(TIMER_SRCS) $(MNEMONIC_SRCS)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@ $(LDFLAGS) $(LIBS)

$(TEST_MNEMONIC_BIN): $(TEST_MNEMONIC_SRCS) $(MNEMONIC_SRCS)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@ $(LDFLAGS) $(LIBS)

# utility.c is #included by the test (it mocks time/time_ms), so it is a
# prerequisite but must NOT be passed to gcc as a separate source.
$(TEST_EPOCH_BIN): $(TEST_EPOCH_SRCS) $(SRC_DIR)/utility.c
	$(CC) $(CFLAGS) $(INCLUDES) $(TEST_EPOCH_SRCS) -o $@ $(LDFLAGS) $(LIBS)

# timer.c in the aplite configuration (MAX_TIMERS 3, "Timer N" names, no laps,
# no test logs). mnemonic.c is in the list to check that it compiles to nothing
# there: a reference to it from timer.c would still link, so the test file
# checks the names too.
$(TEST_TIMER_APLITE_BIN): $(TEST_TIMER_APLITE_SRCS) $(TIMER_SRCS) $(MNEMONIC_SRCS)
	$(CC) $(CFLAGS) -DPBL_PLATFORM_APLITE $(INCLUDES) $^ -o $@ $(LDFLAGS) $(LIBS)

# animation.c is #included by the test (it replaces malloc/free with a counted
# allocator), so it is a prerequisite but must NOT be passed to gcc.
$(TEST_ANIMATION_BIN): $(TEST_ANIMATION_SRCS) $(SRC_DIR)/animation.c
	$(CC) $(CFLAGS) $(INCLUDES) $(TEST_ANIMATION_SRCS) -o $@ $(LDFLAGS) $(LIBS)

# drawing.c in the aplite configuration (no button hint icons, no laps)
$(TEST_DRAWING_APLITE_BIN): $(TEST_DRAWING_SRCS) $(SRC_DIR)/drawing.c
	$(CC) $(CFLAGS) -DPBL_PLATFORM_APLITE $(INCLUDES) $(TEST_DRAWING_SRCS) -o $@ $(LDFLAGS) $(LIBS)

# settings.c is #included by the test. The aplite configuration leaves out the
# AppMessage sync code; the defaults are the same on every platform.
$(TEST_SETTINGS_BIN): $(TEST_SETTINGS_SRCS) $(SRC_DIR)/settings.c
	$(CC) $(CFLAGS) -DPBL_PLATFORM_APLITE $(INCLUDES) $(TEST_SETTINGS_SRCS) -o $@ $(LDFLAGS) $(LIBS)

# plugin_sync.c is #included by the test (it resets the module's statics), so it
# is a prerequisite but must NOT be passed to gcc as a separate source.
$(TEST_PLUGIN_SYNC_BIN): $(TEST_PLUGIN_SYNC_SRCS) $(SRC_DIR)/plugin_sync.c $(SRC_DIR)/plugin_sync.h $(TIMER_SRCS) $(MNEMONIC_SRCS)
	$(CC) $(CFLAGS) $(INCLUDES) $(TEST_PLUGIN_SYNC_SRCS) $(TIMER_SRCS) $(MNEMONIC_SRCS) -o $@ $(LDFLAGS) $(LIBS)

# Run all tests
test: test_timer test_main test_drawing test_timer_multi test_mnemonic test_epoch test_timer_aplite test_animation test_drawing_aplite test_settings test_plugin_sync test_js

# Run individual tests
test_timer: $(TEST_TIMER_BIN)
	./$(TEST_TIMER_BIN)

test_main: $(TEST_MAIN_BIN)
	./$(TEST_MAIN_BIN)

test_drawing: $(TEST_DRAWING_BIN)
	./$(TEST_DRAWING_BIN)

test_timer_multi: $(TEST_TIMER_MULTI_BIN)
	./$(TEST_TIMER_MULTI_BIN)

test_mnemonic: $(TEST_MNEMONIC_BIN)
	./$(TEST_MNEMONIC_BIN)

test_epoch: $(TEST_EPOCH_BIN)
	./$(TEST_EPOCH_BIN)

test_timer_aplite: $(TEST_TIMER_APLITE_BIN)
	./$(TEST_TIMER_APLITE_BIN)

test_animation: $(TEST_ANIMATION_BIN)
	./$(TEST_ANIMATION_BIN)

test_drawing_aplite: $(TEST_DRAWING_APLITE_BIN)
	./$(TEST_DRAWING_APLITE_BIN)

test_settings: $(TEST_SETTINGS_BIN)
	./$(TEST_SETTINGS_BIN)

test_plugin_sync: $(TEST_PLUGIN_SYNC_BIN)
	./$(TEST_PLUGIN_SYNC_BIN)

# The phone script and the plugin, with a mocked Pebble object (needs node)
test_js:
	node --test js/*.test.js

clean:
	rm -f $(TEST_PLUGIN_SYNC_BIN) $(TEST_TIMER_BIN) $(TEST_MAIN_BIN) $(TEST_DRAWING_BIN) $(TEST_TIMER_MULTI_BIN) $(TEST_MNEMONIC_BIN) $(TEST_EPOCH_BIN) $(TEST_TIMER_APLITE_BIN) $(TEST_ANIMATION_BIN) $(TEST_DRAWING_APLITE_BIN) $(TEST_SETTINGS_BIN)
