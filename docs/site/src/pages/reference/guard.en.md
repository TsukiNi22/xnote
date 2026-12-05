+++
title = "Guard: wipe and triggers"
summary = "The one wipe entry point, its fixed order, and the triggers armed while a sensitive base is unlocked."
section = "reference"
order = 5
keywords = "guard wipe panic lock heartbeat idle sleep screen lock unplug signal triggers neutral hardening core dump"
+++

Source: [GUARD.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/GUARD.md).

## Wipe {#wipe}

One entry point, run once whatever the number of callers (a second caller waits and gets the same answer). Fixed order:

| Step | Does |
|---|---|
| 1. announce | SSE `wipe {}` to every stream: the pages go blank first |
| 2. zero | every unlocked sealed or sensitive base zeroed and closed, no final save |
| 3. revoke | session cookies and the ticket dropped; 401 until the next launch |
| 4. close | the app ends 2 s later, so the page can load `/neutral` |

A step that throws is skipped and counted; the next ones still run. A lock never waits for a running wipe and does nothing after one.

## Triggers {#triggers}

Armed while at least one sensitive base is unlocked, disarmed when the last one is locked, checked every second.

| Trigger | Fires when |
|---|---|
| heartbeat | no `POST /heartbeat` for 20 s (the unlock counts as a beat) |
| idle | no request but the beats for 15 min (wipe, or lock) |
| sleep | the suspended time (boot clock minus monotonic clock) grew by 5 s between two checks |
| screen lock | the session goes from unlocked to locked (logind `LockedHint`, loaded at run time; the input desktop on Windows) |
| unplug | the base folder is gone or on another device |
| panic | `POST /panic` |
| signal | `SIGINT` or `SIGTERM` while a sensitive base is unlocked |

## Hardening {#hardening}

At start every role disables core dumps, error reports and ptrace by the same user, and raises the lock limit to its maximum. Secrets live in `crypto::SecureBuffer`: locked pages, out of core dumps, zeroed on free.
