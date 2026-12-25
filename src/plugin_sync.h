//! @file plugin_sync.h
//! @brief Publishes the end time of the next timer to the phone, for the
//! QuickTimer plugin (openspec change next-timer-plugin).
//!
//! The watch sends state, never commands: the UTC epoch second at which the
//! earliest running countdown ends, or 0. PKJS stores it for plugin.js.

#pragma once
#include <pebble.h>
#include "settings.h"

//! Longest time that an exit waits for the phone to acknowledge the value
#define PLUGIN_SYNC_EXIT_WAIT_MS 1000

// No AppMessage on aplite (see settings.h), so no module there
#if SETTINGS_SYNC_FEATURE
//! Call once, after app_message_open()
void plugin_sync_init(void);

//! A message came from the phone, so PKJS is ready
void plugin_sync_js_ready(void);

//! The timers may have changed: send the value if the phone does not have it.
//! Sends nothing while an edit is in progress.
void plugin_sync_update(void);

//! Call for every failed outbox message
void plugin_sync_outbox_failed(DictionaryIterator *iterator, AppMessageResult reason);

//! Call before the app closes itself. With an unsent value and a connected
//! phone, this module takes over: it ignores all buttons on `window`, waits
//! for the ACK or the timeout, and then closes the app.
//! @param window The top window
//! @param deleted Show "Deleted" during the wait
//! @return True if the caller must not close the app
bool plugin_sync_exit(Window *window, bool deleted);

//! True during the exit wait
bool plugin_sync_is_exiting(void);

//! The text to show during the exit wait, or NULL
const char *plugin_sync_exit_message(void);
#else
#define plugin_sync_init() ((void)0)
#define plugin_sync_update() ((void)0)
#define plugin_sync_exit(window, deleted) (false)
#define plugin_sync_is_exiting() (false)
#define plugin_sync_exit_message() ((const char *)NULL)
#endif
