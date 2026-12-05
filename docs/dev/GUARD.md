# Guard: wipe, lock and their triggers (task 2.D)

How the M2 contract of [ARCHITECTURE.md](ARCHITECTURE.md) section 6 ("Bases, levels, lock and wipe") is built in `guard/`.

## Wipe
One entry point, `guard::Guard::wipe(reason)` (and `panic()`), run once whatever the number of callers; a second caller
waits for the end of the first one and gets the same answer. The order is fixed:

| Step | Does | Wired by |
|---|---|---|
| 1. announce | SSE `wipe {}` to every stream: the pages go blank first | core: `Server::publish` |
| 2. zero | every unlocked sealed or sensitive base zeroed and closed, no final save | core: the catalog of 2.C (`Api::wipeAll`) |
| 3. revoke | every session cookie and the ticket dropped, the streams closed after they drain; 401 until the next launch | core: `Server::revoke` |
| 4. close | the app ends, `closeDelay` (2 s) later so the page can load `/neutral` | core: `App::requestStop` |

A step that throws is skipped and counted, the next ones still run. A lock (save, zero, SSE `lock`) never waits for a
running wipe, and does nothing after one.

## Triggers
Armed while at least one sensitive base is unlocked (`Guard::opened(id, folder, true)`), disarmed when the last one is
locked (`Guard::closed(id)`). Checked every second by the guard thread; the probes are read without the guard lock.

| Trigger | Fires when | Source |
|---|---|---|
| heartbeat | no `POST /heartbeat` for 20 s (the unlock counts as a beat) | the route |
| idle | no request of the page but the beats for 15 min (wipe, or lock with `idleAction`) | the server observer |
| sleep | the suspended time (boot clock minus monotonic clock) grew by 5 s between two checks | `CLOCK_BOOTTIME` / `GetTickCount64` vs `QueryUnbiasedInterruptTime` |
| screen lock | the session goes from unlocked to locked (edge only: a stuck hint never loops) | logind `LockedHint` (libsystemd by `dlopen`), Windows input desktop |
| unplug | the folder of a sensitive base is gone or on another device | `stat` `st_dev` / volume serial, polled |
| panic | `POST /panic` | the route |
| signal | `SIGINT` / `SIGTERM` while a sensitive base is unlocked | core, after the run loop |

## Self-destruct and duress
Both run inside the sealed format (`storage/sealed`, task 2.B), not in the guard: after `maxFailures` failed unlocks the two key
slots of `base.xnote`, `base.prev` and the temporary file are overwritten in place, the files and the folder are removed and
the unlock answers `Destroyed` (410 on that same attempt); the `wipe` duress passphrase destroys the real slot inside
`SealedFile::unlock` and opens a fresh empty base of the same mode; a `decoy` one opens the decoy region. `core::BaseOpener`
only reports them (the catalog turns `Destroyed` into 410). `guard::Destruct::shred(folder)` stays for what the format does
not know: after a `Destroyed` outcome the opener shreds what is left of the folder (an unknown file kept it): every file
overwritten with random bytes, flushed, removed (links are removed, never followed). Known limit: flash wear levelling and
copy-on-write file systems may keep old blocks; the Argon2id cost is what protects an offline copy.

## Server hooks
- `Request::secret`: the body of `POST /api/v1/bases` and `POST /api/v1/bases/{b}/unlock`, streamed by a cpp-httplib
  `ContentReader` into a `crypto::SecureBuffer` (16 KiB at most, 413 above); `Request::body` stays empty for them.
  Known limit: httplib reads the first bytes of a request (headers and the start of the body) through its 4 KiB socket
  buffer (`SocketStream::read_buff_`, heap, freed with the connection, not zeroed); its 16 KiB stack buffer of the body
  reader is overwritten by `scrub_stack` right after the read.
- `Server::revoke()`, `Server::setObserver()`, `GET /neutral` (before the session check, after the Host check).
- `ui::Assets::setNoStore()`: a latch, set by `Guard::setOnSensitive` when a sensitive base is opened; the assets lose
  their `ETag` and 304.

## Hardening
`crypto::hardening::hardenProcess()` runs at the start of every role: the picker can open a sensitive base at any time,
and a dump during its unlock would already be too late. Cost for an Open-only session: no core dump and no ptrace by the
same user.

## What the catalog calls (task 2.C)
- `Guard::opened(id, folder, sensitive)` after an unlock or a create of a sealed or sensitive base, `Guard::closed(id)` after
  its lock: the core passes them to the `Api` as an observer of its registry.
- The `create` and `unlock` handlers read `Request::secret` (the raw JSON body in a `SecureBuffer`), not `Request::body`.
- The zero step is `Api::wipeAll()`; the guard already sent `wipe` (step 1), so the API does not publish it again.
