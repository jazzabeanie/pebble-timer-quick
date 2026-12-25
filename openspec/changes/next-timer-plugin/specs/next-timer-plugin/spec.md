## ADDED Requirements

### Requirement: Publish the next timer end time
The app SHALL send the UTC epoch second at which the earliest running countdown ends, or 0 when no countdown runs. Paused timers, stopwatches and ended countdowns SHALL NOT count.

#### Scenario: Several timers
- **WHEN** two countdowns run and one is paused
- **THEN** the value is the earlier end of the two running countdowns

#### Scenario: No countdown
- **WHEN** only stopwatches and paused timers exist
- **THEN** the value is 0

### Requirement: Send on change
The app SHALL send the value when it differs from the last confirmed value, only after the phone script is ready, and not during an edit.

#### Scenario: Unchanged value
- **WHEN** the value equals the last confirmed value
- **THEN** no message is sent

#### Scenario: Edit in progress
- **WHEN** the user presses buttons on an edit screen
- **THEN** nothing is sent until the edit ends

### Requirement: Wait briefly before exit
On each exit that the app controls, with the phone connected and an unconfirmed value, the app SHALL save timers and schedule wakeups, send, and close on the ACK or after 1000 ms. It SHALL ignore buttons during the wait.

#### Scenario: Delete
- **WHEN** the user holds Down to delete the only running countdown
- **THEN** the screen shows "Deleted" until the ACK or the timeout, and the app closes

#### Scenario: Nothing to send
- **WHEN** the phone is disconnected or the value is confirmed
- **THEN** the app closes at once

#### Scenario: The send finds no phone
- **WHEN** a send during the wait fails as "not connected"
- **THEN** the app closes at once, also if the connection check reported a phone

#### Scenario: Countdown ends during the wait
- **WHEN** another countdown reaches zero during the wait
- **THEN** its alarm is shown and the app stays open

### Requirement: Recover from a failed send
Without an ACK the app SHALL persist a "needs sync" flag and send the current value at the next launch.

#### Scenario: Timeout
- **WHEN** no ACK arrives before the app closes
- **THEN** the next launch sends the value again

### Requirement: Plugin output
The plugin source `timer/next` SHALL give the timestamp only while it is in the future, and otherwise no instance.

#### Scenario: Past time
- **WHEN** the stored time is in the past
- **THEN** the source returns no instance

### Requirement: aplite is unchanged
The aplite build SHALL NOT contain the messaging code.

#### Scenario: aplite release build
- **WHEN** the aplite release build is checked
- **THEN** it has no `app_message_open` symbol
