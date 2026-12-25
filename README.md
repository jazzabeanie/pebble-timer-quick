# pebble-timer-quick

> **Warning:** Updating to this version will erase any previously saved timers.
> The persisted timer format changed (larger names, more slots, lap data), so
> the stored-data version was bumped and existing timers are reset on the first
> launch after the update.

QuickTimer is a timer app for the Pebble Smartwatch, intended to be the fastest
way to start a timer or stopwatch. Made for people that think needing 5 seconds
to set a countdown timer or stopwatch is far too long. With QuickTimer, rest
assured that you are not fiddling away precious moments of your life.

QuickTimer starts counting as soon as you open the app. First press the button,
then think how long the timer needs to be. If you want a timer for 1 minute
and it takes you 6 seconds to start the timer, then your timer will be off by
10%, and that can be life or death. If you like your soft boiled eggs cooked
for exactly 6 minutes and 20 seconds, QuickTimer will help you get the gooey
texture you desire.

QuickTimer works by pressing buttons to increment the countdown timer by set
amounts (1, 5, 20, 60). Once you get used to this, you can set a timer without
even looking at your watch. Here's how it works:

- Open the app
- You enter new timer mode where each button press adds a given amount of minutes
  to the total countdown time
- After 3 seconds of inactivity your timer is set
- If you don't press anything, QuickTimer goes into stopwatch mode instead
- Once you are in counting mode, you can edit your timer, restart your timer,
  or you can enable repeat timers
- Timers that are in alarm can be repeated, snoozed for 5 minutes, or silenced
  to become post timer stopwatches.

Based on [YclepticStudios/pebble-timer-plus](https://github.com/YclepticStudios/pebble-timer-plus).

![New Timer instructions](https://github.com/jazzabeanie/pebble-timer-quick/blob/master/instructions_new_timer.png?raw=true)
![Counting Timer instructions](https://github.com/jazzabeanie/pebble-timer-quick/blob/master/instructions_counting_timer.png?raw=true)

## Buttons

### New timer mode

- Back: Add 1 hour
- Up: Add 20 mins
- Select: Add 5 mins
- Down: Add 1 min
- Hold Up: Toggle reverse direction (increments become decrements)
- Hold Select: Switch to EditSec mode (seconds granularity)
- Hold Down: Quit app and delete timer

After 3 seconds of inactivity, the timer is set and transitions to counting mode.

### EditSec mode (seconds granularity)

- Back: Add 60 seconds
- Up: Add 20 seconds
- Select: Add 5 seconds
- Down: Add 1 second
- Hold Up: Toggle reverse direction
- Hold Select: Switch back to New mode (minutes granularity)
- Hold Down: Quit app and delete timer

### EditRepeat mode

Entered by holding Up while in counting mode (countdown timers only).

- Back: Reset repeat count to 0
- Up: Add 20 repeats
- Select: Add 5 repeats
- Down: Add 1 repeat
- Hold Down: Quit app and delete timer

### Renaming a timer (voice dictation)

Each timer is given an automatic name when created. While setting a timer (in
**New** or **EditSec** mode) you can rename the active timer by voice using the
Up+Back chord:

1. Press and **hold Up first** (Up must already be held — pressing Back on its own
   just does its normal action).
2. While still holding Up, press **Back**. This opens a dictation session, and the
   text you speak becomes the timer's name.

Requirements:

- The **Voice naming** setting must be enabled. It is on by default (configurable in the app settings).
- Only available on microphone-equipped Pebbles — every platform *except* aplite
  (i.e. not on the original Pebble or Pebble Steel).
- Requires a connected phone, since dictation uses the Pebble phone app.

### Counting mode

- Up: Enter edit mode
- Select: Toggle play/pause
- Down: Extend high-refresh display rate
- Back: Quit app
- Hold Up: Toggle repeat mode on/off (countdown only)
- Hold Select (running): Restart timer to original length
- Hold Select (paused): Reset to 0:00 and enter EditSec mode
- Hold Down: Quit app and delete timer

**Stopwatch display (paused milliseconds):** When a stopwatch is *paused* and its
elapsed time is under one hour, the display shows milliseconds (e.g. `1:23.456`)
so you can read off a precise split. Milliseconds are hidden while the stopwatch
is running, hidden once it reaches an hour (the display stays `H:MM:SS`), and are
never shown for countdown timers.

**Lap Stopwatch** (setting, off by default; not available on the original Pebble /
Pebble Steel): when enabled, Select on a running timer records a lap — a paused
snapshot in a new slot, named `Lap [n]: <name>` — instead of pausing, and flashes
between the lap and the original for 5 seconds. A genuine stopwatch's header shows
its `@`-prefixed start time (e.g. `@12:45-->`) instead of `00:00-->` when the
setting is off; an overtime countdown always keeps its original base-length header
regardless of the setting. See `docs/button-functions.md` for the full reference.

### Alarm mode

When a countdown timer expires, it enters alarm mode (vibrating).

- Up: Silence alarm and enter edit mode
- Select: Silence alarm and toggle play/pause
- Down: Snooze (add 5 minutes)
- Back: Silence alarm (timer continues as stopwatch)
- Hold Up: Repeat timer (restart with original length)
- Hold Select: Restart timer from original length (running)
- Hold Down: Quit app and delete timer

## Quickness

The table below compares the number of button presses required to set timers in
QuickTimer versus in the default Pebble timer.

```
| Timer Amount | QuickTimer | Default Pebble Timer |
|--------------|------------|----------------------|
| 1 min        | 2          |  5                   |
| 2 min        | 3          |  6                   |
| 3 min        | 4          |  7                   |
| 4 min        | 4          |  8                   |
| 5 min        | 2          |  5+                  |
| 6 min        | 3          |  5+                  |
| 7 min        | 4          |  5+                  |
| 8 min        | 5          |  5+                  |
| 9 min        | 5          |  5+                  |
| 10 min       | 3          |  5+                  |
| 11 min       | 4          |  5+                  |
| 12 min       | 5          |  5+                  |
| 13 min       | 6          |  5+                  |
| 14 min       | 5          |  5+                  |
| 15 min       | 4          |  5+                  |
| 16 min       | 5          |  5+                  |
| 17 min       | 6          |  5+                  |
| 18 min       | 5          |  5+                  |
| 19 min       | 4          |  5+                  |
| 20 min       | 2          |  5+                  |
| 25 min       | 3          |  5+                  |
| 30 min       | 4          |  5+                  |
| 35 min       | 5          |  5+                  |
| 40 min       | 3          |  5+                  |
| 45 min       | 4          |  5+                  |
| 50 min       | 5          |  5+                  |
| 55 min       | 4          |  5+                  |
| 59 min       | 4          |  5                   |
| 60 min       | 2          |  5                   |
| stopwatch    | 1          |  x                   |
```

## Countdown on your watchface

QuickTimer publishes the end time of your next timer as a Pebble plugin (source `timer/next`, a timestamp). Any watchface that accepts plugin data can show a countdown to it.

- It needs Pebble mobile app 2.0.0 or later.
- Paused timers and stopwatches do not count.
- When you leave the app with a change the phone does not have yet, the app can stay open for up to 1 second.
- If the phone is disconnected, the value is sent the next time you open QuickTimer.
- Not on the original Pebble (aplite).

## Original Pebble (aplite) limits

The original Pebble and Pebble Steel (aplite) have a 24KB app region for the
code, the data, and the heap. The alarms have priority there: every part of the
alarm delivery is in the aplite build. To make space, aplite has:

- 3 timers (32 on the other watches)
- "Timer 1", "Timer 2", "Timer 3" as timer names (no mnemonic names)
- no button hint icons (the buttons do the same)
- the default settings only (the phone settings page has no effect)
- no lap stopwatch, no "Delete all" row, no input guard

See "Aplite limits" in `docs/button-functions.md` for the details.

## Building

- install SDK almost according to https://developer.repebble.com/sdk/
  - install node
  - `sudo apt install libsdl1.2debian libfdt1 libsndio7.0`
  - `brew install uv`
- create virtual env `conda create --prefix conda-env python=3.10` and activate it with `conda activate conda-env`, although i think it works up to python 3.13
- `uv pip install pebble-tool` (5.5 or later; the plugin needs SDK 4.44 or later)
- `pebble sdk install latest`
- `pebble build`
- `pebble install --emulator basalt`

Once it's set up, just run:

- `conda activate conda-env`
- `pebble build`
- `pebble install --emulator basalt`,

If you need to regenerate the placeholder button icon assets, run the generator script manually (it is not part of the standard build):

- `python tools/generate_icons.py`

If installing to the emulator fails:

- build and install the pebble-demo, or some other project that you know works
- `pebble clean`
- `uv pip install --upgrade --reinstall pebble-tool`
- `rm -rf ~/.pebble-sdk`
- `pebble sdk install latest`

## Tests

### Units Tests

Unit tests use [cmocka](https://cmocka.org/) and can be run without the Pebble SDK.

**Dependencies:** `gcc` and `make` (typically pre-installed on Linux; on Debian/Ubuntu: `sudo apt install build-essential`). The cmocka library is pre-installed in `vendor/cmocka_install/`.

To run all tests:

```bash
cd test
make test
```

To run a specific test suite:

```bash
# Run legacy timer logic tests
make test_timer

# Run main app logic tests (including bug fixes)
make test_main

# Run the timer and drawing tests in the aplite configuration
# (3 slots, "Timer N" names, no button hint icons)
make test_timer_aplite test_drawing_aplite

# Run the animation tests (heap use, a full heap does not stop the app)
make test_animation

# Run the next timer plugin tests: the watch module, then the phone script
# and plugin with a mocked Pebble object (needs node)
make test_plugin_sync test_js
```

To clean up test artifacts (removes the compiled binaries):

```bash
cd test
make clean
```

This is only needed if you're troubleshooting build issues and want a fresh rebuild. The Makefile automatically rebuilds when source files change, so cleaning is rarely necessary during normal development.

### Functional Tests

Functional tests run on the Pebble emulator to verify UI behavior and button interactions.

**Dependencies:**
- Python 3.10+ and the Pebble SDK (in conda-env)
- Python packages: `pip install -r requirements.txt`

Note: The tests use EasyOCR (deep learning-based) for text recognition, which provides better accuracy for the custom LECO 7-segment style font compared to traditional OCR engines like Tesseract. EasyOCR downloads its models (~100MB) on first run.

Tests are moving to inspecting logs instead of relying on OCR. App logs are read directly from the emulator's pypkjs WebSocket (see `_LogStream` in `test/functional/conftest.py`); every `install()` blocks until the app's `TEST_STATE:init` line is observed, so a test only starts once the app is confirmed running with logs flowing. See `test_log_based.py`.

The functional tests make a **test build** (`QT_TEST_BUILD=1 pebble build`, set by `conftest.py`). On aplite only a test build has the `TEST_STATE` log lines; the aplite release build (a plain `pebble build`) leaves them out to save space. On every other platform the two builds are the same. The build prints which kind it is. Do not release a test build.

A test session checks that its build is a test build, and at its end it makes a release build again, so `build/` does not keep the test build (set `QT_KEEP_TEST_BUILD=1` to skip that). Do not run `pebble build` or a second pytest session while a session runs: the first replaces the app under test, and the end of the second stops every emulator.

`test/check_build.sh` makes both builds and checks what the aplite and basalt binaries contain. It leaves a release build in `build/`.

At the end of a run, the summary "app faults and failed allocations" lists every crash, failed allocation, and failed image load that the app logged.

To run functional tests (runs on basalt by default):

```bash
./test/functional/run_pytest.sh
```

or

```bash
cd test/functional
python -m pytest test_create_timer.py -v
```

To run on a specific platform:

```bash
python -m pytest -v --platform=basalt
```

To run a specific file:

```bash
python -m pytest test_create_timer.py -v --platform=basalt
# or
python -m pytest ./test/functional/test_create_timer.py -v --platform=basalt
```

To run on ALL emulator platforms (aplite, basalt, chalk, diorite, emery):

```bash
python -m pytest test_create_timer.py -v --all-platforms
```

To save screenshots for debugging:

```bash
python -m pytest test_create_timer.py -v --save-screenshots
```

AI Agents run tests like so: 

```
cd test/functional && ../../conda-env/bin/python -m pytest test_repeat_counter_visibility.py -v --platform=basalt 2>&1
```
