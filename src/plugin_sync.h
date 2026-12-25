#pragma once
#include <pebble.h>
#include "settings.h"

// PROTOTYPE (next-timer plugin): proves watch -> PKJS -> localStorage -> plugin
// with fixed offsets, and measures the timing. Not the final module.
#if SETTINGS_SYNC_FEATURE
// Start the timing measurement
void plugin_sync_init(void);
// A message came from the phone, so PKJS is ready
void plugin_sync_js_ready(void);
// Send the exit value. Returns true if the module closes the app itself (on the
// ACK or on the timeout); false if the caller must close it now.
bool plugin_sync_exit(Window *window);
#else
#define plugin_sync_init() ((void)0)
#define plugin_sync_exit(window) (false)
#endif
