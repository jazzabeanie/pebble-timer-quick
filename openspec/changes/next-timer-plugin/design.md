## Context

Route: watch app -> AppMessage (key 18) -> PKJS -> localStorage -> `plugin.js` -> any watchface. A prototype proved the route on the emulator and on a real watch.

## Decisions

- **State, not commands.** Each message carries the UTC epoch second at which the next countdown ends, or 0. The value is `start_ms + length_ms`, so it does not move between sends.
- **What counts.** Running countdowns only: the current cycle of a repeating timer, and a snoozed timer. Ringing or held alarms, paused timers and stopwatches do not count.
- **When to send.** At each event that ends a user action or an alarm. During an edit nothing is sent; the end of the edit sends the result.
- **Confirmed value.** The last ACKed value is persisted. A "needs sync" flag is set before each send and cleared on the ACK.
- **PKJS ready.** Any inbox message marks the phone script as ready.
- **Exit wait.** Only with the phone connected and an unconfirmed value: save the timers and schedule the wakeups first, then wait for the ACK, at most 1000 ms. All buttons are ignored. A countdown that ends during the wait shows its alarm and cancels the exit.
- **aplite.** The module compiles to nothing.

## Risks

- The phone script may need more than 1 s to start. A quick open, delete and exit then closes before the send; the next launch sends the value.
- A firmware long press on Back cannot be delayed; the next launch sends the value.
- PKJS has no `refreshSources` in the emulator. Subscribers can then be up to 60 s late (`suggestedRefreshIntervalSec`).
