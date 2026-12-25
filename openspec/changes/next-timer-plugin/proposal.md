## Why

A watchface cannot read another app's Wakeup API events, so it cannot show a countdown to QuickTimer's next timer. Pebble Plugins (mobile app 2.0.0+, SDK 4.44+) let QuickTimer publish that time to any watchface.

## What Changes

- The watch sends the end time of the earliest running countdown (or "none") to the phone script, which stores it for a plugin source `timer/next`.
- On exit with an unsent change, the app stays open for up to 1 second to get the ACK.
- The manifest moves from `appinfo.json` to `package.json` with a `pebble.plugin` block.

## Capabilities

### New Capabilities

- `next-timer-plugin`: publishing the next timer end time, including the exit wait and recovery.

### Modified Capabilities

None.

## Impact

- `src/plugin_sync.c` (new), `src/main.c`, `src/timer_list.c`, `src/settings.c`, `src/js/pebble-js-app.js`, `plugin.js` (new).
- aplite has no AppMessage: no change in behaviour or memory use.
- A build needs SDK 4.44 and pebble-tool 5.5.
