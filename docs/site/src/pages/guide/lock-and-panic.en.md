+++
title = "Lock, panic and protections"
summary = "Lock, the panic key, the wipe triggers of a sensitive base, the failure counter, self-destruct and the duress passphrase."
section = "guide"
order = 3
keywords = "lock panic esc wipe heartbeat idle sleep hibernation screen lock unplug failure counter self-destruct duress decoy wipe sensitive neutral"
+++

## Lock {#lock}

The Lock button of the guard bar saves the base, zeroes its secrets and returns to the picker. Idle can lock instead of wiping when it is set so. See [Bases and levels](page:bases-and-levels#unlock).

## Panic {#panic}

Press `Esc` three times within 1.2 seconds (or call `POST /api/v1/panic`). xnote wipes at once:

1. every open page blanks (SSE event `wipe`);
2. every unlocked sensitive base is zeroed **without a final save** (the last 250 ms of writes are lost);
3. the session cookies are revoked: the API answers 401 until xnote is launched again, and a new launch ticket never redeems;
4. the app closes 2 seconds later, after the page loaded `/neutral`, a blank page that clears the browser cache and storage.

## Triggers {#triggers}

While a sensitive base is unlocked, these also run the wipe (or the lock for idle), with no page request:

| Trigger | Fires when |
|---|---|
| Heartbeat | no `POST /heartbeat` for 20 s (the page sends one every 5 s from a Web Worker); the page itself wipes after 2 failed beats or 35 s without an event |
| Idle | 15 minutes without a request of the page but the heartbeats |
| Sleep, hibernation | the machine was suspended (the boot clock moved ahead of the monotonic clock by more than 5 s) |
| Screen lock | the session goes from unlocked to locked (logind on Linux, the input desktop on Windows) |
| Unplugged medium | the folder of the base is gone or on another device |
| Signal | `SIGINT` or `SIGTERM` |

A lost server is never reconnected by itself: relaunch xnote and unlock again.

## Failure counter and self-destruct {#counter}

The counter of wrong passphrases is written and flushed **before** the key derivation, so cutting the power during an attempt does not give a free try. At the limit (5 by default) both key slots of the file and of its copies in the folder (`base.prev`, the temporary file) are overwritten, then the files and the folder are removed; the answer is `410 install.base_destroyed`. With a limit of 0 there is no self-destruct and the counter is best effort, so a base on a read-only medium still opens.

> [!WARNING]
> The counter stops guessing **through xnote**. It is not authenticated: whoever can write the file can reset it, and a copy of the file has no counter. Against an offline copy only the passphrase strength and the Argon2id cost protect you.

## Duress passphrase {#duress}

An optional second passphrase that opens something else, with the same answer, the same delay and no flag:

| Action | Effect |
|---|---|
| `decoy` | opens a different base of the same mode that knows nothing of the real one |
| `wipe` | destroys the real slot, re-seals its own as an ordinary base in the same write as a real unlock, then opens an empty base |

Without a duress passphrase the second slot and region are random bytes of the same sizes, so the file does not say whether one exists.

> [!WARNING]
> A decoy is credible only if it is filled and used like a real base. An empty decoy tells its own story. The holder of a `wipe` passphrase can also read its flag offline.

More limits: [Known limits](page:known-limits#limits).
