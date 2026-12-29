# xnote architecture (real app)

How the C++20 application is built. What it must do is the validated specification of the mockup: `poc/SPEC.md` on
branch `poc` (copied to `docs/dev/SPEC.md` by task 1.C). Its table "Simulated in the mockup / done by the real app" is
the checklist of this page.

Related: [DEPENDENCIES.md](DEPENDENCIES.md) (third-party code), [ROADMAP.md](ROADMAP.md) (milestones and tasks),
[RULES.md](RULES.md) (rules of the implementation sessions).

## 1. Process model
One binary per OS, `xnote` (ELF) and `xnote.exe` (PE). The launch context picks the role, the role picks the front-end.

| Role | When | What runs |
|---|---|---|
| main app | no base next to the binary (ex: installed by `dnf`) | install wizard, base discovery (Open bases only), migration |
| base launcher | `--bases-dir`, a base given on the command line, or a base in the `bases` folder next to the binary | picker (or the single base), then the app |
| `serve` | `xnote serve [--lan \| --tailscale \| --bind <addr>]` | the server only, no window |
| `--tty` | forced, or no window backend with a terminal | terminal UI on the same services |
| internal | `xnote --internal-tor <tor options>` | the embedded Tor, a child of the core |

```text
xnote (core)  HTTP 127.0.0.1:<random port>, services, open bases, workers
 |- window    in-process: WebKitGTK (Linux, dlopen) / WebView2 (Windows), on the main thread
 |            or a child: chromium / edge --app --user-data-dir=<RAM dir>, or the default browser
 |- xnote --internal-tor   child: SOCKS5 + control port on 127.0.0.1, cookie auth
 `- OSINT tools            children: argument array, no shell, timeout, output cap
```

- Children die with the core: `PR_SET_PDEATHSIG` on Linux, a Job object with `KILL_ON_JOB_CLOSE` on Windows.
- The core stops when the window closes, on `SIGINT` / `SIGTERM` / console close, or on a wipe trigger.
- One core per install: a second launch focuses the running window and ends (see "Second launch" below).
- Window order (SPEC "UI"): system webview, Chromium-like `--app` with a RAM profile, default browser, `--tty` / `serve`.
  The browser is never used for a sensitive base.

## 2. Modules
| Module | Namespace | Does | libutils | Third-party |
|---|---|---|---|---|
| core | `xnote::core` | `App` (role, run, stop), service registry, CLI, event bus | `ArgParser`, `Settings`, verbose, exceptions | - |
| storage | `xnote::storage` | base folder, schema and migrations, records, revisions, blobs, sealed bases | - | SQLite |
| crypto | `xnote::crypto` | `SecureBuffer`, AEAD, KDF, envelope, random, hashes, keys, TOTP, hardening | `Base64Codec` | OpenSSL, BLAKE3, Monocypher |
| search | `xnote::search` | FTS5 index, tiers, c2dmp fuzzy, completion, trigrams, phonetic key | `c2dmp` | SQLite FTS5 |
| server | `xnote::server` | HTTP, launch ticket, router, SSE, assets, E2E transport | - | cpp-httplib |
| api | `xnote::api` | JSON handlers per resource, validation, error mapping | exceptions | yyjson |
| ui | `xnote::ui` | embedded `web/` pack, `--web-dir` in Debug builds | - | - |
| window | `xnote::window` | WebKitGTK, WebView2, Chromium `--app` and browser backends | `SharedObject`, `Process` | webview (Windows) |
| tty | `xnote::tty` | terminal screens, keys, mouse, styles | `iomanip`, `cli` | - |
| net | `xnote::net` | route (Tor / direct), embedded Tor, HTTP client, proxy rules | `Process`, `Pipe` | tor, libevent, libcurl |
| links | `xnote::links` | status, preview, Internet Archive fallback, cleaned reader, tracker filter | - | lexbor, libcurl |
| osint | `xnote::osint` | tool catalogue, `PATH` detection, runner, findings | `Process`, `Pipe`, `Poll` | - |
| transfer | `xnote::transfer` | containers and data formats, import detection | `Base64Codec` | libarchive, liblzma, zstd, pugixml, md4c, libharu |
| mcp | `xnote::mcp` | JSON-RPC server, 5 modes, author and `ai` tag, inbox, call log | - | yyjson |
| migration | `xnote::migration` | change matrix, backup, dry run, apply | - | - |
| install | `xnote::install` | wizard, role detection, binary copy, picker, aliases, settings lock | - | - |
| guard | `xnote::guard` | wipe triggers: panic, idle, unplug, sleep, heartbeat, failures, duress | `Scheduler` | - |
| graph | `xnote::graph` | node / edge data shared by the Profiler and Notebook graphs | - | - |
| notebook | `xnote::notebook` | pages, `[[links]]`, backlinks, journal, tasks, tables, media | - | md4c |
| profiler | `xnote::profiler` | entities, relations, timeline, sources, answers, text rules | `c2dmp` | - |
| vault | `xnote::vault` | entries, TOTP, secure reveal, generator, strength and reuse | - | OpenSSL |

A module depends only on modules above it in this list. Exceptions: `api` calls every service, and the mode modules
use `graph`, `search` and `storage`.

## 3. C++ layout
```text
include/xnote/<module>/*.hpp        public headers, one class per file (cpp-class layout)
src/xnote/<module>/*.cpp            implementation; src/xnote/main.cpp builds core::App and runs it
src/xnote/window/{linux,windows}/    platform backends, selected in CMake (SRC_WINDOWS / SRC_LINUX)
tests/xnote/<module>/*.cpp          GTest, one file per class or close group
tests/fixtures/                     fake data only: *.example, 192.0.2.0/24, 555 numbers

A large module has one sub-folder per domain, the same in include/, src/ and tests/:
  api/{routes,wire}                 HTTP handlers per resource / JSON and error answers
  core/{app,base}                   the run and its front-ends / opening and listing the bases
  notebook/{content,demo,tables}    pages and links / demo and starter data / tables
  tty/{editor,term}                 text editors / keys, grid and painting
web/js/core/<domain>                base, ui, viewers, search, content, data, shell, strings
web/js/views/<mode>/<domain>        the screens of a mode by domain (the file numbers keep the load order)
web/tests/<mode>/                   node tests, one folder per mode plus core/ and app/
cmake/sources/<module>.cmake        SRC_<MODULE> list of the module (explicit, no GLOB)
cmake/tests/<module>.cmake          test sources of the module
cmake/config/exceptions/<module>.json  error codes of the module (libutils-exception)
cmake/deps/<name>.cmake             one third-party target per file
third_party/<name>/                 vendored sources at a pinned version, with their LICENSE
web/                                the UI (from poc/), its node tests in web/tests/
docs/dev/                           these pages, SPEC.md, UI.md, changes/ (CHANGELOG fragments)
```

- The root `CMakeLists.txt` includes every `cmake/sources/*.cmake` and `cmake/deps/*.cmake` by name.
  A session adds files to its own module list, never to the root file ([RULES.md](RULES.md)).
- The template class `xnote::Notebook` becomes the Notebook mode service; `xnote::core::App` owns the run.

## 4. Storage
### Base folder
```text
<install>/xnote, xnote.exe            the binaries
<install>/<base folder>/base.xnote    SQLite file (Open) or sealed envelope (encrypted)
<install>/<base folder>/blobs/<id>    media and documents, encrypted like the base
<install>/<base folder>/base.prev     the previous saved version (atomic swap)
<install>/<base folder>/.lock         running core
```

The first bytes tell the kind: `SQLite format 3\0` (Open) or `XNOTE\0` (sealed).

### Schema (document store)
| Table | Holds |
|---|---|
| `meta` | format, mode, real name, created, change number (+1 per record write), level flags, settings locked by the install |
| `records` | `seq` (creation order, list cursor), `kind`, `id` (client id or ULID, unique per kind), `data` (JSON), `rev`, `created`, `updated`, `deleted` |
| `revisions` | record `seq`, `rev`, `author`, `ai`, `date`, `op`, full JSON snapshot (`null` after a delete) |
| `edges` | `from` (kind + id), `kind`, `to` (kind + id, may not exist yet): relations, `[[links]]`, backlinks |
| `blobs` | `id`, `size`, `mime`, keyed hash for dedup |
| `search` | FTS5 table on the text of each record and language |
| `inbox`, `mcp_log` | MCP proposals and call log |

- One JSON document per record keeps the POC data shapes; each mode validates its kinds in C++.
- Content languages live in the JSON (`{"en": ..., "fr": ...}` or a universal value).
- History works like git: revert writes a new revision, purge deletes old revisions, then `VACUUM`.
- Schema changes are numbered migrations in `storage/Schema.cpp` (`PRAGMA user_version`), run at open after a backup
  in `base.prev`. Migration 1 (M1) creates `meta`, `records`, `revisions` and `edges`; the other tables come with the
  migration of their milestone.

### Sealed base
Task 2.B, code in `storage/sealed/`. Format version 1. Every integer is big endian.

**Threat model.**
- Protects the content against anyone holding the file (a copy, a stolen disk) without a passphrase, and against guessing
  through xnote itself (failure counter, self-destruct).
- A duress passphrase opens a credible base instead of the real one, and nothing in the file says whether a duress
  passphrase exists.
- Out of scope: a running machine already compromised (keylogger, root), and guessing on an offline copy, where the
  counter does not exist and only the passphrase strength and the Argon2id cost protect.
- Not hidden: the clear fields below, the size of each region (within 12 %), and which region changed between two copies
  of the file taken at different times.

#### File layout
```text
offset  size  field
0       6     magic "XNOTE\0"
6       2     format version (1)
8       16    counter record A: seq (u32), failures (u32), check (8)
24      16    counter record B: same layout
40      4     H: bytes from offset 44 to the end of the header check (65536 at most, equal to the sum of the fields)
--- binding part: written once at creation, never changed ---
44      16    file id (random, never shown; binds slots and regions to this file)
60      16    Argon2id salt
76      12    Argon2id memory (KiB), iterations, lanes (u32 each)
88      1     mode: 0 notebook, 1 profiler, 2 vault
89      1     level: 1 (encrypted) or 3 (restricted)
--- clear part: listing, readable without the passphrase, the only copy of these values ---
90      1     maxFailures: 0 (off) to 50
91      1     A, then A bytes: alias (UTF-8, 1 to 192 bytes)
.       1     D, then D bytes: display name (UTF-8, 0 to 255 bytes, 0 = none)
--- slots ---
.       76    slot 0: nonce (12) || AES-256-GCM of 48 bytes || tag (16)
.       76    slot 1: same layout
.       16    L0, L1: size of region 0 and region 1 (u64 each)
.       16    header check
--- body ---
.       L0    region 0: save salt (16) || envelope (crypto::envelope, 1 MiB records)
.       L1    region 1: same layout
EOF           the file ends exactly after region 1
```

- **Binding bytes** `B` = bytes 0 to 8 (magic, version) followed by the binding part (offsets 44 to 90). Slot `i` is sealed
  with AAD `B || "slot" || i`, region `i` with AAD `B || "region" || i` (the envelope adds its stream id, record index and
  last flag). A slot or a region moved to another file or swapped with the other one fails its tag. Mode and level are
  in `B`: fixed at creation and authenticated. A level change is a migration (SPEC: modes change only by a migration of
  the main app, and the main app does not open sealed bases), which writes a new file. A forged mode or level makes every
  slot fail (accidental damage is caught first by the header check); whoever can write the file can delete it anyway.
- **Slot plain text** (48 bytes): the 256-bit data key of region `i`, one flag byte (bit 0 = `wipe`: destroy the other slot
  when this one opens), 15 zero bytes. Slot `i` always opens region `i`. The key of the slot is the Argon2id output of
  the passphrase with the shared salt (`crypto::kdf::argon2id`, 32 bytes).
- **Region key**: each save draws a new 16-byte save salt and seals the region with
  `hkdf(data key, save salt, "xnote/sealed/region")`, so the random 96-bit nonces of the envelope never pile up under one
  key across saves (the format of `crypto::envelope` is unchanged; its stream id is not readable before the first
  record, hence a salt of the storage).
- **Region plain text**: `N` (u64) || the SQLite image (`N` bytes, `sqlite3_serialize`) || zero bytes up to `P`, the
  Padme size of `8 + N` with 1 MiB at least. Padme (Nikitin et al., PURBs, 2019) rounds to a size that leaks
  O(log log N) bits, overhead at most 12 %. `N` is 1 GiB at most (SQLite memdb limit; more is `StorageTooLarge`).
- **Header check**: the first 16 bytes of HKDF-SHA-512 (`crypto::kdf::hkdf`, empty salt, info `xnote/sealed/header`)
  of bytes 0 to 8 and 40 to the end of `L1`. It covers everything but the counter, slots included. It is a keyless
  checksum: it catches damage (a bit flip), not an attacker, who can recompute it. A failed check is
  `StorageBaseInvalid` and burns no try: a damaged salt or slot must not count wrong passphrases up to a self-destruct.
- **Read limits**, all checked before any KDF or counter write: magic, version (higher = `StorageSchemaTooNew`), `H`,
  the field lengths, the header check, `L0 - 16` and `L1 - 16` valid envelope sizes (`crypto::envelope::plainSize`), the file size
  exactly `44 + H + L0 + L1`, then `kdf::check` on the parameters plus a storage cap of 1 GiB of Argon2id memory (a
  forged header must not make the machine run out of memory). Else `StorageBaseInvalid`.

**Clear fields.** maxFailures, alias and display name must be readable without the passphrase (listing, counter) and
change after creation (rename, settings), so they are in no AAD and the clear header is their only source, for the real
base and the decoy alike: no copy in `meta`, nothing to compare, so a rename of the real base leaves no trace a decoy
could see. Limit: whoever can write the file can change them, which gives nothing beyond what they can already do (reset
the counter, delete the file). `meta` keys of a sealed region: `level` (the same as the binding part), `owner`, and
`duress` (`none`, `decoy`, `wipe`; the decoy region always says `none`). Open bases record `level` (0 or 2) too, the hook
asked by 2.C; a base of M1 without `level` reads as 0.

**Base id.** The base id (`b-` + 12 hex) is the folder name, chosen by `install/`, and is not stored in the file. The
file id is internal, never shown, and only binds the parts of one file together.

#### Duress
- **Two slots and two regions, always.** The real base takes slot `r` and region `r`, with `r` drawn at random at
  creation (0 or 1), so a position says nothing.
- **Duress `decoy`.** The other slot holds the duress key with flag 0, exactly like a real slot. Its region is a full
  base of the same mode, created empty with the same `meta` values (name, owner, created, level, `duress = none`). It answers like the real one and can be filled to look used. A slot knows only its own region, and
  the real base holds no key, flag or reference to the decoy (only `duress` in its own encrypted `meta`). So nothing the
  holder of the duress passphrase can decrypt points to a second passphrase. This is why a real save cannot re-encrypt
  the decoy region: the real base cannot open it.
- **Duress `wipe`.** The other slot holds flag `wipe`, and its region is the same kind of empty base. When this slot
  opens, one in-place write per file (`base.xnote`, then `base.prev` and `base.xnote.tmp` when they exist), each followed
  by one `fsync`, covers the counter reset, random bytes over slot `r`, the surviving slot sealed again with flag 0 (same
  key, new nonce) and the new header check: the same write and `fsync` as a real unlock (step 6 below), and from then on
  even the holder of that passphrase sees an ordinary slot. Then the empty base opens. The answer is the same `200` as for the
  real passphrase. The next save writes random bytes over region `r` (same size). The user sees a base of the same mode
  and name, empty. The real passphrase then fails like any wrong passphrase. On disk the file now looks like a base
  without duress.
- **No duress.** The other slot is 76 random bytes. The other region is random bytes of the size of an empty padded
  region (`16 + sealedSize(1 MiB)`), the size an untouched decoy has too. An unused slot cannot be told from a used one
  without its passphrase (AES-GCM output is random-looking).
- **One KDF per try, both slots tried.** The two slots share the salt: one Argon2id run gives the key, and both slots are
  always tried (no early exit). Real and duress passphrases must differ (`StorageInvalidSpec` at creation).
- **What a copy of the file tells, without a passphrase.** That it is a sealed xnote base; its mode, level, alias,
  display name, maxFailures and current failure count; the Argon2id parameters; the size of each region within 12 %.
  It does not tell whether a duress passphrase exists, which slot is the real one, the real name, the owner, the dates
  or the records. With two copies taken at different times: which region changed in between, so which one is in use.
- **What the holder of the duress passphrase can learn.** Everything in the decoy, and that the other region exists
  with its size. They can work offline on a copy, so they learn whatever xnote could compute for them, timing included:
  the unlock takes longer for a bigger region (decryption and deserialization), which tells nothing beyond that.
  Offline, they can also read the `wipe` flag of a wipe passphrase (it must be readable with that passphrase alone), but
  the real data still needs the real passphrase. Limits written in the user docs: a decoy is credible only when it holds
  content of a plausible size next to the real region, and when it is used from time to time.

#### Failure counter and self-destruct
- **Records.** The counter is two 16-byte records, A and B, at a fixed offset. `check` = the first 8 bytes of HKDF-SHA-512
  of `file id || seq || failures` (info `xnote/sealed/counter`). The valid record with the higher `seq` holds the count.
  A write goes to the other record (`seq + 1`) and is followed by `fsync`, so a torn write leaves the previous record
  intact. Two invalid records (damage) start again at 0, with a warning. A save writes both records valid, failures 0
  (`seq + 1` and `seq`), so a saved file never shows damage.
- **No authentication.** The counter is written without the passphrase, so whoever can write the file can reset it: it
  stops guessing through xnote, not on a copy (section 5 "Known limits"), and can change the clear `maxFailures` too.
- **One unlock**, holding `<folder>/.lock` from start to end, so no other core writes the file meanwhile:
  1. Read and check the header (limits above). Nothing is written yet.
  2. If `maxFailures > 0` and `failures >= maxFailures` (a destroy cut short): destroy, `Destroyed`.
  3. Write `failures + 1`, then `fsync`. With `maxFailures > 0`, a counter that cannot be written refuses the unlock
     (`StorageIo`): otherwise a read-only medium or mount would bypass the counter. With `maxFailures = 0` the write is
     best effort, so a base on a read-only medium still opens.
  4. Argon2id (KDF queue, `install/`), then both slots.
  5. No slot opens: `remaining = maxFailures - failures`. At 0: destroy, `Destroyed` (this very answer is the 410).
     Otherwise `WrongPassphrase` with `remaining`, or none when `maxFailures` is 0 (the count still goes on).
  6. A slot opens: one in-place write of bytes 8 to the end of the header (the counter record `failures = 0`, the other
     bytes as they are, or the `wipe` changes above), then one `fsync` (best effort with `maxFailures = 0`). Then decrypt
     the region and open it.

  A kill or a power loss during steps 4 and 5 keeps the try counted. A kill during step 3 happens before any KDF, so no
  result was learned.
- **Destroy.**
  1. Overwrite both slots (and the header check) with random bytes, in place, in `base.xnote`, `base.prev` and
     `base.xnote.tmp`, with `fsync` after each. From then on, nothing decrypts, even with the passphrase.
  2. Remove these files (and `blobs/` from M4), release `.lock`, remove the folder, and `fsync` the parent folder.

  A crash between these steps leaves a file whose counter is already at the limit: the next unlock ends the destroy
  without a KDF (step 2). `install/` answers 410 from then on.
- **Wear leveling limit.** On SSDs and flash (wear leveling), on copy-on-write file systems (btrfs, the Fedora default;
  ZFS; APFS), and in snapshots and backups, the old slot bytes can survive in blocks the overwrite did not reach. A
  forensic image of the disk can bring them back. They then still need the passphrase and the Argon2id cost. The same
  holds for the `wipe` duress. This is written in the user docs.

#### Open, save, memory
- **Open.**
  1. Stream region `r` through `crypto::EnvelopeReader` into a `crypto::SecureBuffer`.
  2. Check `N`, then copy the image into a `sqlite3_malloc64` block (the zeroing allocator) and wipe the buffer.
  3. Call `sqlite3_deserialize` (`FREEONCLOSE | RESIZEABLE`, plus `READONLY` for a read-only open) on a fresh
     connection. Then the pragmas, the `meta` checks and the migrations, all in memory.

  A failed tag after a good slot is `StorageBaseInvalid` (damage, no try counted). The counter is written even for a
  read-only open.
- **Save**, on the base worker:
  1. Get the image with `sqlite3_serialize` (`SQLITE_SERIALIZE_NOCOPY`: no second copy of the plain text).
  2. Write `base.xnote.tmp` (`0600`; Windows: no share for writing): the header (both counter records valid with failures
     0, the clear fields of the session, slots as read, the new `L0` and `L1`, the check), then the two regions in order.
     Region `r` is a new save salt and a new envelope under its region key (new stream id, new nonces) of
     `N || image || zeros`. The other region is copied byte for byte from `base.xnote`,
     or replaced by random bytes after a `wipe`.
  3. `fsync` the file, close it, rename it over `base.xnote` (Windows: `MoveFileExW` with `MOVEFILE_REPLACE_EXISTING |
     MOVEFILE_WRITE_THROUGH`), then `fsync` the folder (Linux).

  Any error removes the tmp file and leaves `base.xnote` as it was. The worker keeps the base dirty and tries again at
  the next trigger, and the lock reports `StorageIo`.
- **When.** A committed write arms a save 250 ms later. The writes that follow inside that window join it. A save that
  takes longer simply delays the next one. Lock means stop the writes, save now, close. A wipe (panic) closes without a
  save. Dirty means the total changes of the connection moved (`sqlite3_total_changes64`). A crash loses at most the
  last 250 ms of writes, and the file on disk is always a whole old version or a whole new one.
- **`base.prev`.** Before a migration, the current `base.xnote` is copied as is (encrypted bytes). A destroy and a `wipe`
  overwrite its slots and remove it.
- **SQLite memory.**
  - The process allocator is `SQLITE_CONFIG_MALLOC` with adapters over `crypto::memory::allocate`, `release`,
    `reallocate` and `sizeOf`. Every freed or moved block is wiped. The adapters handle the `int` sizes (a negative or
    too large one is refused) and `xRoundup` to 16 bytes. `xInit` and `xShutdown` do nothing.
  - It is installed once per process (`std::call_once`), before the first SQLite call (core start, and every storage
    entry). If SQLite is already initialized, the install throws `StorageAllocator`.
  - Lookaside is off (`SQLITE_CONFIG_LOOKASIDE 0, 0`): its slots are reused without being freed, so they would escape the
    wipe.
- **Pragmas of a sealed connection.** `secure_delete = ON`, `temp_store = MEMORY`, `journal_mode = MEMORY`,
  `mmap_size = 0`, `foreign_keys = ON`, `trusted_schema = OFF`.
- **Locked pages.** `crypto::memory::allocate` is plain `calloc`: the SQLite heap is wiped on free, not locked against
  swap (the `SecureBuffer`s are locked). No `mlockall` (`RLIMIT_MEMLOCK` is 8 MiB by default and `MCL_FUTURE` turns
  allocations into failures). Swap is a known limit, written in the user docs by 2.Z: the Fedora default is zram (RAM
  only), a disk swap must be encrypted. A locked arena can come later.
- **Later milestones.** A passphrase change seals slot `r` again with the same salt and parameters, and must overwrite
  slot `r` of `base.prev` too. An Argon2id parameter upgrade needs both passphrases, since the slots share the salt and
  the parameters.
- **Blobs (M4).** The same envelope under a per-blob key: see "Blobs" below.

#### Code (`storage/sealed/`) and the storage hook
| File | Holds |
|---|---|
| `SealedType.hpp` | sizes and limits, `UnlockStatus`, `DuressAction`, `Counter`, `Header`, `CreateSpec`, `UnlockResult` |
| `Format.hpp` | header parse / serialize, binding bytes and AADs, header and counter checks, Padme |
| `SealedFile.hpp` | one sealed file: probe, create, unlock (counter, slots, `wipe`), read a region, atomic save, destroy |
| `Allocator.hpp` | the `SQLITE_CONFIG_MALLOC` adapters and their install |
| `Image.hpp` | the in-memory connection: deserialize, pragmas, serialize |
| `File.hpp` | one file: positioned reads and writes, `fsync`, atomic replace, folder `fsync` (Linux and Windows) |

Hook (additive, the M1 API unchanged; `unseal` / `seal` because `Base::unlock_` already names the folder lock):
- `Base::create(folder, mode, name, level = 0)` records the level of an Open base, and `Base::getLevel()` reads it.
- `Base::createSealed(spec, passphrase, duress)` writes a new sealed base and leaves it open.
- `Base::unseal(passphrase, read_only)` returns `{status, remaining, counterReset}` (`counterReset`: both counter
  records were damaged, a warning to log). `Base::save()`, `Base::wipe()` and `Base::isDirty()` complete it.
  `Base::open()` on a sealed file is `StorageBaseLocked`, `Base::unseal()` on an open base `StorageNotSealed`.
- `Base::setListing(alias, displayName, maxFailures)` (and `BaseWorker::setListing`, a job) changes the clear fields
  of an unsealed base, written by the next save; `Base::getSealed()->getHeader()` reads them. A closed base is read
  with `SealedFile::probe(folder)`, which never writes.
- `CreateSpec::params` holds the Argon2id cost (the crypto defaults; the tests use a small one).
- `BaseWorker::unseal(folder, passphrase, read_only, result)` and `BaseWorker::createSealed(folder, spec, passphrase,
  duress)` are factories that run on the worker thread (the KDF included). `unseal` returns `nullptr` unless the base
  opened.
- `BaseWorker::seal()` is the lock: final save, `StorageIo` when it fails, closed anyway. `BaseWorker::wipe()` is the
  panic: no save, the queued jobs get `StorageBaseClosed`.
- The 250 ms save timer of the worker loop.
- New codes: `StorageNotSealed`, `StorageInvalidSpec`, `StorageTooLarge`, `StorageAllocator`. Wrong passphrase and
  self-destruct are outcomes (`UnlockResult`), not exceptions.

### Blobs
Task 4.B, code in `storage/blobs/`, API in [api/M4-4B.md](api/M4-4B.md). Media and documents too big for a record
(images, video, audio, GIF, PDF, 3D models): a record of kind `media` holds the metadata and the id of the blob.

**Files.** `<base folder>/blobs/<id>`, one file per blob, `id` = 16 random bytes in lower case hex (32 characters), drawn
at upload: never derived from the content, the name or the base. An upload writes `<id>.part` (`0600`; Windows: no
sharing), then `fsync`, then renames it to `<id>` (`MOVEFILE_WRITE_THROUGH`), then `fsync` of the folder. Limits: 4 GiB per
blob, 2 uploads at once per base, and the free space of the folder must cover the size of the file. Types accepted: png, jpeg,
webp, avif, gif, mp4, webm, ogg, quicktime, mp3, flac, wav, m4a, opus, pdf, glTF (json, glb), OBJ, STL. Never accepted:
svg, html, xml, javascript, archives, executables (active content in a file the app serves from its own origin).

**Open base.** The plain bytes of the file, nothing else.

**Sealed base.** The file is a `crypto::envelope` of the stored bytes (stream id 16 bytes, then records of 1 MiB, the last
one 0 to 1 MiB; an empty stream is one empty record), written by `EnvelopeWriter` while the body arrives: the plain text
exists only in one `SecureBuffer` chunk, no plain temporary file, never the whole file in RAM.
- **Keys.** The base keeps two keys derived from the data key of the open region, in `BlobStore` (the data key itself
  stays in `SealedFile`, `Base::subKey`):
  `blobRoot = hkdf(data key, {}, "xnote/blob")` and `dedupKey = hkdf(data key, {}, "xnote/blob/dedup")`, then
  `blobKey(id) = hkdf(blobRoot, {}, "xnote/blob/" + id)`. HKDF-SHA-512, 32 bytes. The per-blob key is derived when a read
  record or an upload starts and dies with it. The decoy region has another data key, hence other keys: its blobs and
  the real ones never open under each other's key.
- **AAD.** The AAD of the caller is `"xnote/blob/v1" || id`; the envelope adds `stream id || index (u64 BE) || last`. The
  key already binds the id; the AAD binds it twice, so a file renamed to another id fails its first tag.
- **Random access.** Record `i` sits at `16 + i * RECORD_SIZE` (`RECORD_SIZE` = 12 + 1 MiB + 16); the number of records is
  `max(1, ceil(stored / 1 MiB))` and the last one carries `last = 1`. A `Range` opens only the records it covers
  (`crypto::aead::decrypt` with the AAD above, the layout of `Envelope.hpp`; a test checks it against `EnvelopeWriter`).
  The file size must equal `envelope::sealedSize(stored)`, else `StorageBlobDamaged`. A tampered, reordered, swapped
  or truncated record fails its tag and the answer is cut (nothing unauthenticated is ever sent).
- **Read window.** One record (1 MiB) at a time: decrypted into a `SecureBuffer` under the shared lock of `BlobStore`, handed to
  the socket after the lock is released, so a slow client never holds `close()`. `lock` and panic call `BlobStore::close()`,
  which waits for the record being decrypted at most, wipes both keys and makes every later or running read and upload end
  with `StorageBaseClosed`: a download stops at the next record boundary.
- **Padding.**
  - **Restricted base (level 3, sensitive):** every blob is padded with Padme (Nikitin et al., PURBs, 2019): `stored = padme(size)`,
    at most 12 % more, zero bytes after the data and inside the envelope (so encrypted). The row keeps the true `size`, `Range`
    and `Content-Length` use it, a `Range` never reaches the padding, and the file-size check is `sealedSize(padme(size))`. A
    file of a known size can no longer be recognised by the exact size of its file.
  - **Encrypted base (level 1):** no padding. Known limit, written in the user docs: the file size is the plain size plus 28
    bytes per MiB, so a known file can be recognised by it.

**Table `blobs`** (migration 2, the next of `Schema::getMigrations`):
```sql
CREATE TABLE blobs (
    id TEXT PRIMARY KEY NOT NULL,   -- 32 hex
    size INTEGER NOT NULL,          -- plain bytes (the true size, padding not counted)
    mime TEXT NOT NULL,             -- the sniffed type; the type of the API is derived from it
    hash TEXT NOT NULL UNIQUE,      -- 64 hex: SHA-256 (Open) or HMAC-SHA-256 under dedupKey (sealed)
    created INTEGER NOT NULL        -- unix ms
) WITHOUT ROWID;
```
- **Dedup hash.** Open base: SHA-256 of the plain bytes. Sealed base: HMAC-SHA-256 under `dedupKey`, so the hash
  alone says nothing, and a copy of two bases' tables cannot tell that they hold the same file (the table is inside
  the encrypted region anyway). The padding is not in the hash. Computed while the body streams. A second upload of the
  same content in the same base deletes its own file and answers the first id (`reused: true`); the find and the insert are
  one job of the base worker, so two uploads of one content cannot both insert. No cross-base dedup.
- **Type.** The first 4096 bytes are sniffed (magic numbers) and checked against the declared `Content-Type`: the sniffed
  type wins inside a family, another family is `415 storage.blob_mime`. The stored `mime` is the sniffed one and the
  only one ever sent back.

**References.** Not counted: a blob is used when a `media` record holds its id in `blob` or `poster`
(`BlobTable::liveUser`). `DELETE /blobs/{id}` is refused (409 `storage.blob_in_use`) while a record that is not deleted
uses it; otherwise row and file go at once. A record that was deleted (revertible) or an old revision keeps a blob
alive for the automatic sweep, never for `DELETE`: reverting to such a version then shows a blob that answers 404.

**Orphan sweep** (`BlobService::sweep`, at open and after a history purge, on the worker and the store):
- rows that no record (deleted ones included) and no revision snapshot mentions, older than 24 h, are removed (row, then file);
- `<id>.part` files and files without a row, older than 24 h (mtime), are removed. On a sealed base a file without a
  row is removed only when its first record opens under our key for that id: a duress base keeps the blobs of both
  regions in one folder, and the real base must not delete the decoy's (nor the reverse), which fail this test and stay.
- It returns the rows it removed and their sizes (`SweepResult`), for the purge of 4.D. **It never counts, logs or returns a
  number taken from the folder** (a file count, a folder size, "kept N foreign files"): see "The decoy view" below.

**Delete.** Level 0 (Open, not sensitive): unlink. Level above 0 (encrypted or sensitive): one pass of random bytes over the
file, `fsync`, then unlink, so the plain file system does not keep the old (encrypted, but decryptable with the data key)
blocks as an easy undelete. Limit as in "Failure counter and self-destruct": on SSD, flash, btrfs / ZFS / APFS and in
snapshots the old blocks can survive; they are ciphertext and still need the passphrase.

**Wipes.**
- **Self-destruct** (`SealedFile::destroy_`): the key slots of `base.xnote`, `base.prev` and the temporary file are
  overwritten in place and flushed FIRST (`overwrite_slots`, three files), then the files are removed, then `blobs/`
  (`remove_all`). From the first step nothing decrypts, even before the blob files are gone. `guard::Destruct::shred` then
  overwrites and removes whatever is left of the folder, `blobs/` included (it walks the folder recursively).
- **The `wipe` duress.** The answer must take the time of a real unlock, whatever the number and the size of the blobs: a
  synchronous overwrite of GiBs would show that something was wiped. So `SealedFile::unlock` (wipe branch), after the slot
  write and its `fsync`, calls `BlobShred::start`: one atomic `rename` of `blobs/` to `blobs.old-<12 hex>`, an empty `blobs/`
  for the new base, then a detached thread overwrites each file of the renamed folder with random bytes, flushes and removes it,
  then the folder. A crash before it ends leaves `blobs.old-*`, which every `BlobStore` construction (every open and unlock)
  finishes in the background. The key slot is gone first, so the data was already unreadable. Test: the answer with 200 MiB
  of blobs is not slower than with none.
- Panic and lock close the `BlobStore` (keys wiped, uploads aborted: a `.part` of a sealed base is ciphertext).
- An Open sensitive base (level 2) has plain blobs on disk, like its plain `base.xnote`: panic zeroes memory only.

**The decoy view.** A duress base keeps the blob files of both regions in one folder; the real region cannot hide its files
from the holder of the duress passphrase (they are ciphertext of a size, a date and a name). What the decoy region must not do
is count them: no API answer and no log line gives a number taken from the folder. `GET /b/{b}/blobs/usage` is the sum of the
rows of the open region (`count`, `bytes`) and `duress`, read from the region's own `meta` (`decoy` or `wipe` in the real region,
always `none` in the decoy): the web (4.E) shows its one-time notice "files of a base with a duress passphrase are visible
beside the decoy" when `duress` is true at an upload.

**What a copy of the folder tells** (sealed base, no passphrase): that `blobs/` exists, how many files, their sizes (level 3:
within Padme, 12 % at most; level 1: the plain size plus 28 bytes per MiB) and their dates; not the type, the name, the
content or which blob a record uses. A duress base lists the blobs of both regions together.

**Known limits** (written in the user docs by 2.Z / 4.Z):
- The plain chunks pass through cpp-httplib `std::string` buffers on upload and on download (not zeroed, like the M2 socket buffer).
- The webview's media pipeline and PDF.js hold the decoded content (pixels, audio, pages, meshes) out of reach of xnote's
  zeroing; the reload on lock is the mitigation.
- The dates (`mtime`, `ctime`) of the blob files are visible on the disk; the sweep and the grace use them.
- Level 1 file sizes (no padding), the sizes and count of the blob files of any sealed base within the Padme bound.
- Flash, copy-on-write file systems and snapshots keep old blocks after an overwrite or a delete.

## 5. Crypto and memory
| Need | Primitive | From |
|---|---|---|
| base and blob encryption | AES-256-GCM, 96-bit random nonces | libx `x::security` (OpenSSL EVP) |
| passphrase key | Argon2id (RFC 9106), m = 64 MiB, t = 3, p = 4 | OpenSSL 3.2+ `EVP_KDF` |
| sub-keys | HKDF-SHA-512 | OpenSSL |
| randomness | `getrandom(2)` / `BCryptGenRandom` through `RAND_bytes` | OpenSSL |
| server E2E | CPace on X25519 (Elligator 2), then XChaCha20-Poly1305 | Monocypher; noble-curves and noble-ciphers in the page |
| vault hashes | SHA-2, SHA-3, BLAKE2b, Argon2id; BLAKE3 | OpenSSL; BLAKE3 C |
| vault keys | Ed25519, RSA 3072 / 4096, ECDSA P-256, OpenSSH format with bcrypt-pbkdf | OpenSSL; OpenBSD `bcrypt_pbkdf` |
| TOTP | HMAC-SHA-1 / SHA-256, RFC 6238 | OpenSSL |

- No homemade primitive. Every format and protocol has test vectors from its RFC or reference implementation.
- libutils `AESKey` works on `std::string`; secrets never go through it (a string can leave copies).
- `crypto::SecureBuffer`: `mlock` / `VirtualLock`, `MADV_DONTDUMP`, zeroed by `OPENSSL_cleanse` on free and resize.
- Process hardening for a sensitive base: core dumps off (`RLIMIT_CORE`, `PR_SET_DUMPABLE`), no swap of secret pages,
  Windows error reporting dumps off.
- Sensitive bases send `Cache-Control: no-store`; secrets cross the API only through `reveal`, never in a list.
- Known limits, written in the user docs:
  - the page of the webview holds what it shows, out of reach of xnote's zeroing (mitigation: a reload on lock);
  - the self-destruct counter stops guessing inside xnote, not on an offline copy (the Argon2id cost does).

## 6. JSON API (UI <-> server)
### Transport
- HTTP/1.1 on `127.0.0.1:<random>`. The window opens `/?ticket=<random>`; the ticket (single use, 30 s) becomes an
  `HttpOnly`, `SameSite=Strict` cookie.
- Every request checks, in this order: `Host` (exactly `127.0.0.1:<port>` or `localhost:<port>`: DNS rebinding), the method
  (`GET`, `POST`, `PUT`, `PATCH`, `DELETE` only), the session cookie, `Origin` (exactly `http://127.0.0.1:<port>` or
  `http://localhost:<port>`, required on every write, `null` refused), `Sec-Fetch-Site` when sent (`same-origin` or `none`),
  `Content-Length` (8 MiB at most) and `Content-Type` (`application/json` on a body). No CORS header is ever sent.
- Every answer carries `Content-Security-Policy: default-src 'self'` (no inline script or style, no object, no framing),
  `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer` and `Cache-Control: no-store` (unless the answer sets its own, as the assets do).
- The ticket is 32 random bytes (hex), compared in constant time, and dies on its first use, right or wrong. `GET /?ticket=`
  answers 302 to `/` with the cookie (`xn_session`, `HttpOnly`, `SameSite=Strict`, `Path=/`).
- Server mode (LAN / Tailscale): a second listener apart from the loopback one, which gives nothing but the page until
  CPace pairing; then every request (method, path, query, body), answer and event goes through one sealed tunnel, the
  routes inside stay the same (`docs/dev/api/M10.md`).

### Conventions
- Success: `{"data": ..., "rev": <n>}`. Error: HTTP status and `{"error": {"code": "storage.conflict", "message": ..., "info": ...}}`.
  The `code` values are the exception codes of `cmake/config/exceptions/<module>.json`: `StorageConflict` is sent as
  `storage.conflict` (first word = module, the rest in snake case).
- Writes carry `author`; `If-Match: <rev>` on update and delete (409 on conflict).
- Lists: `?limit=&cursor=&fields=`, cursor pagination, only the fields asked.
- Read-only open: every write answers 403 `storage.read_only`.

### Wire shapes
This section is the contract of `XN.api` / `XN.store` (`docs/dev/UI.md` points here) and of `web/demo/fake-api.js`.

| Shape | JSON |
|---|---|
| record | `{id, rev, created, updated, data}`: `data` = the document without its id |
| one record | `{data: record, rev}` (201 on create) |
| list | `{data: [record], rev, next}`: `rev` = change number of the base, `next` = cursor or `null` |
| write body | `{author, id?, data}` on `POST`; `{author, data}` on `PUT` / `PATCH` (`DELETE`: `?author=`) |
| error | `{error: {code, message, info}}`: `info` is `null`, `{detail}` (a 4xx explains itself) or `{rev}` on a 409 |
| base (`GET /bases`) | `{id, alias, displayName, name, mode, kind, level, encrypted, sensitive, readOnly, owner, created, locked, open, refused}` (M2, see "Bases, levels, lock and wipe") |
| change event | `event: change`, `{base, kind, id, op, rev, author}` |

- `created`, `updated`: ISO 8601 UTC text (`2026-12-04T09:30:00.000Z`); a date-only prefix is valid for the fake.
- `id`: `[A-Za-z0-9._-]{1,128}`, not starting with `.` (no colon, no slash). A `POST` keeps the proposed id when free, else
  409 `storage.conflict`; without one the server makes an opaque id. The journal uses its date (`2026-12-04`) as id.
- `kind`: `[a-z0-9_]{1,32}`, else 400 `storage.invalid_kind`. The data set of calendar events is `calendar`, served at
  `/b/{b}/calendar`: `/b/{b}/events` is never a record list, it is the change stream.
- `PATCH` is a JSON merge patch (RFC 7386) of `data`; `PUT` replaces it. Both need `If-Match`: the revision read, bare or
  quoted. `DELETE` too; it answers `{data: null, rev}` with the revision of the deletion.
- `limit` is 1 to 1000 (100 by default, 0 or more than 1000 gives 1000); `cursor` is opaque, `next` of the previous page;
  `fields` keeps only these members of `data`. `rev` of a list is the change number of the base when it was read.
- `author`: the display name (string, 128 bytes at most). The server adds `ai` for MCP writes; histories give
  `{author, ai, date, op}`. `op`: `create`, `update`, `delete`, `revert`. `kind` of a base: `open` or `sealed`; `level`: see "Bases, levels, lock and wipe".
- Events: `change` (above), `lock {base}`, `wipe {}`, `job {id, kind, state, progress, stage}`, `heartbeat {}` every 15 s. At most 3
  streams are open at once. `lock` and `wipe` are detailed in "Bases, levels, lock and wipe".

| Status | Code | When |
|---|---|---|
| 400 | `api.bad_request` | body not JSON or too deep, `data` missing or not an object, bad id, `If-Match`, `limit` or cursor |
| 400 | `storage.invalid_kind`, `storage.invalid_id` | kind or id refused by the storage |
| 400 | `install.invalid_level`, `install.invalid_alias`, `install.invalid_passphrase` | create or unlock body refused by the rules of "Bases, levels, lock and wipe" |
| 400 | `install.invalid_target` | wizard or scan path: not absolute, not a folder, not writable, not a listed removable drive (`info.detail`) |
| 400 | `storage.invalid_cursor` | `cursor` that is not the `next` of a previous page |
| 400 | `notebook.invalid`, `notebook.limit`, `notebook.unknown_kind` | Notebook data refused by its validation (shape, size, kind) |
| 401 | `server.unauthorized` | no valid session cookie |
| 403 | `server.bad_host`, `server.bad_origin`, `server.bad_ticket` | `Host`, `Origin` / `Sec-Fetch-Site`, launch ticket refused |
| 403 | `storage.read_only` | write on a read-only open |
| 403 | `install.wrong_passphrase` | unlock refused (`info.remaining`), see "Bases, levels, lock and wipe" |
| 403 | `install.role_refused`, `install.settings_locked` | wizard outside the main app role; settings of a base the main app role found (M3) |
| 403 | `install.level_refused` | the main app role is asked to unlock a non-Open base (encrypted or sensitive) |
| 404 | `server.not_found` | unknown route |
| 404 | `api.base_not_found` | unknown base in `/b/{b}` |
| 404 | `storage.not_found` | unknown or deleted record |
| 405 | `server.method_not_allowed` | route exists for other methods (`Allow` lists them); also `OPTIONS` and `HEAD` |
| 409 | `storage.conflict` | `If-Match` older than the record (`info.rev` = current), or the proposed id taken |
| 409 | `install.not_sealed`, `install.already_unlocked`, `install.unlock_busy`, `install.base_exists` | see "Bases, levels, lock and wipe" |
| 409 | `install.busy`, `install.binary_missing`, `install.launch_refused`, `install.alias_taken` | a wizard job is running; the binaries of an OS asked are not in the package; the job to launch is not a finished install job or its binary is gone; the new alias is used by another base of the install (M3) |
| 410 | `install.base_destroyed` | the self-destruct counter reached 0: the base is gone |
| 413 | `server.payload_too_large` | body over 8 MiB (blobs have their own route) |
| 415 | `server.unsupported_media` | a body that is not `application/json` |
| 423 | `api.base_locked`, `storage.base_locked` | sealed base not unlocked |
| 428 | `api.precondition_required` | `PUT`, `PATCH` or `DELETE` without `If-Match` |
| 503 | `server.too_many_streams` | a fourth `/events` stream |
| 504 | `api.timeout` | the base worker did not answer in 15 s |
| 500 | `storage.io` | the base folder cannot be read or written (no detail) |
| 500 | `server.internal`, `storage.sql`, ... | nothing internal leaves the process: no detail |

The web relies only on the HTTP status and on `storage.conflict` (409).

### Routes (`/api/v1`)
| Route | Does |
|---|---|
| `GET /session` | `role` (device), `appRole` (`main` / `launcher` / `serve`), `window` (`{kind, name}`), version, UI language, route, flags of the open base, `launchBase` (id of the locked base given on the command line, else `null`) |
| `GET /bases`, `POST /bases` | bases of the install (alias, mode, level, locked); create one |
| `POST /bases/{b}/unlock`, `POST /bases/{b}/open`, `POST /bases/{b}/lock` | passphrase in a `SecureBuffer`, read-only flag; open an Open base (no passphrase), read-only flag; wipe and close |
| `GET /install`, `GET /install/targets` | install state (role, folder, binaries available); folders and removable drives the wizard can write to (M3) |
| `POST /install/check`, `POST /install`, `POST /jobs/{j}/launch` | wizard: check the choices (no write, no secret); run it as a job; start the copy it wrote (M3) |
| `POST /bases/scan` | main app: search a folder or the usual places for bases and list them (M3) |
| `GET`, `PUT /bases/{b}/settings` | alias, display name and failure limit of a base, with the settings lock (M3) |
| `POST /heartbeat` | the page proves it is alive while a sensitive base is unlocked |
| `GET /neutral` | blank page shown after a wipe (no cookie needed) |
| `GET /b/{b}/{kind}`, `POST /b/{b}/{kind}` | list, create |
| `GET`, `PUT`, `PATCH`, `DELETE /b/{b}/{kind}/{id}` | read, replace, merge patch, delete |
| `GET /b/{b}/{kind}/{id}/history`, `POST .../revert` | versions, revert |
| `POST /b/{b}/{kind}/{id}/reveal` | one secret field (sensitive bases), base64, `no-store` |
| `GET /b/{b}/search`, `GET /b/{b}/complete` | search tiers and c2dmp; completion (M5, see "Search") |
| `GET /b/{b}/search/status`, `POST /b/{b}/search/rebuild` | index state (`building` with its progress), rebuild job (M5) |
| `GET /b/{b}/search/related`, `POST /b/{b}/search/classify`, `GET`, `PUT /b/{b}/palette/recents` | related records, section and tag proposals, palette recents (M5) |
| `GET /search?from=` | search across the unlocked bases the window may see (M5) |
| `GET /b/{b}/graph` | nodes, edges, categories, counts |
| `POST /b/{b}/blobs`, `GET /b/{b}/blobs/{id}` | upload (streamed); download with `Range` |
| `POST /b/{b}/export` | the exported file, built in memory ([api/M8.md](api/M8.md)) |
| `POST /import/inspect`, `POST /import/run` | detect, list contents, conflicts; run (one JSON line, then the file) |
| `GET`, `PUT /b/{b}/network` | route, sources and state of Tor ([api/M9.md](api/M9.md)) |
| `POST /b/{b}/links/check`, `/b/{b}/links/reader` | link status, cleaned page |
| `POST /b/{b}/websearch` | search of one tab |
| `GET /b/{b}/osint/tools`, `POST /b/{b}/osint/run` | catalogue with detection; run |
| `POST /vault/generate` | passwords, passphrases, SSH keys, hashes, tokens |
| `GET`, `PUT /settings` | app and base settings, with the install lock rules |
| `GET`, `PUT /mcp`, `GET /mcp/log`, `GET`, `POST /mcp/inbox` | MCP settings, log, proposals |
| `GET`, `PUT /server`, `GET /devices`, `DELETE /devices/{d}` | server mode, paired devices |
| `POST /migration/plan`, `POST /migration/run` | matrix and dry run; apply |
| `POST /panic` | wipe now |
| `GET /events` | SSE: changes, jobs, lock, wipe, heartbeat |

| Mode | Kinds |
|---|---|
| Notebook | `pages`, `journal`, `tasks`, `media`, `bookmarks`, `snippets`, `tables`, `templates`, `calendar` |
| Profiler | `entities`, `relations`, `events`, `sources`, `findings`, `rules` |
| Vault | `entries`: account, totp, apikey, document, ssh, gpg, seed, card, wifi, note |

### Bases, levels, lock and wipe (M2 contract)
Owners: `install/` (task 2.C: discovery, creation, `/bases` routes), `guard/` (2.D: panic, heartbeat watchdog, wipe),
`storage/sealed/` (2.B: header, slots, counter), `web/` (2.E). The routes below are under `/api/v1`; every answer follows
"Conventions" and carries `Cache-Control: no-store`.

**Level.** `level = (encrypted ? 1 : 0) + (sensitive ? 2 : 0)`: 0 Open, 1 encrypted only, 2 sensitive only, 3 Restricted.
`encrypted` is `kind: "sealed"`; a sensitive base that is not encrypted stays `kind: "open"` (memory hardening, `no-store`
and the wipes apply, nothing to unlock). Presets of a request: `open` = 0, `restricted` = 3, `custom` = the two switches.
Rules by mode (SPEC "Levels"): `notebook` accepts level 0 only, `vault` needs `encrypted`, `profiler` accepts any level; a
violation is 400 `install.invalid_level` (`info.detail`). Every unlocked sensitive base lives only in RAM, mlocked.

**Base shape** (`GET /bases` items, `POST /bases` and unlock answers):
`{id, alias, displayName, name, mode, kind, level, encrypted, sensitive, readOnly, owner, created, locked, open, refused}`.
- `id`: `[a-z0-9-]{1,64}`, the base folder and the `{b}` of the routes. Sealed bases get a random id (`b-` + 12 hex), never
  derived from a name, so the folder leaks nothing.
- `alias`: the listing name, always set. A sealed base: generated or chosen at creation, stored in clear. An Open base: its name.
- `displayName`: the optional custom listing name of a sealed base (clear, readable without the passphrase), else `null`.
  The picker shows `displayName ?? alias`.
- `name`, `owner`, `created`: the real values, `null` while the base is locked (they are encrypted).
- `locked`: `true` for a sealed base that is not unlocked. `open`: this base is the one the window works on.
  `readOnly`: the unlocked base was opened read-only (`false` while locked).
- `GET /bases` lists every discovered base (next to the binary, in the install folder), sorted by `alias`, never opening
  one. `{data: [base], rev: 0, next: null}`. The main app role lists every base it finds; a non-Open one (level above 0) comes
  with `locked: true` and `refused: true` (`false` in the other roles) so the UI shows the warning: the main app opens Open
  bases only.

**Aliases.** Themes `animals`, `objects`, `plants`, `minerals` (the default theme is picked at random). A duplicate gets a
counter: `Otter`, `Otter (2)`, `Otter (3)`. An alias is 1 to 48 characters of letters, digits, space, `-`, `_`, `(`, `)`,
else 400 `install.invalid_alias`.

**`POST /bases`** creates a base in the install folder; 201 `{data: base, rev: 0}`. The new base is already unlocked
(`locked: false`, `open: true`): the creator just typed the passphrase.
```text
{ "mode": "notebook" | "profiler" | "vault",
  "preset": "open" | "restricted" | "custom",
  "encrypted": bool, "sensitive": bool,        // custom only, ignored otherwise
  "name": "<real name, 1..128 bytes>", "owner": "<optional, 128 bytes>",
  "alias": "<optional>", "theme": "<optional theme of the generated alias>",
  "displayName": "<optional>", "displayNameAck": true,   // displayName needs the ack of the clear-text warning
  "passphrase": "<base64>",                    // required when encrypted
  "duress": { "passphrase": "<base64>", "action": "decoy" | "wipe" },   // optional, encrypted only
  "maxFailures": 5 }                           // 0 = no self-destruct, 1..50, default 5
```
- `alias`, `theme`, `displayName`, `duress`, `maxFailures`: sealed bases only (400 `api.bad_request` otherwise).
  `displayName` without `displayNameAck: true` is 400 `install.invalid_alias`.
- `passphrase`: base64 of 1 to 1024 bytes, decoded straight into a `SecureBuffer`; missing for an encrypted base, not
  base64, empty, too long, or equal to the duress one: 400 `install.invalid_passphrase`.
- A folder collision is 409 `install.base_exists` (nothing is written). A failed create leaves no folder.
- The main app role creates Open bases only; a level above 0 there is 403 `install.level_refused`.

**`POST /bases/{b}/unlock`**: body `{"passphrase": "<base64>", "readOnly": false}`; `readOnly` is optional.
- 200 `{data: base, rev}`: `locked: false`, `readOnly` as asked, `open: true`. The answer is the same for the real and the
  duress passphrase (no flag, no timing hint beyond the KDF): `decoy` opens the decoy base, `wipe` destroys the real base and
  opens a fresh empty base of the same mode. Both run inside the sealed format (`SealedFile::unlock`, task 2.B), so the
  answer and its timing are those of any unlock; the opener only reports the outcome.
- Wrong passphrase: 403 `install.wrong_passphrase`, `info: {remaining: <n> | null}` (failures left before the
  self-destruct, `null` when `maxFailures` is 0). The counter is in the base header (2.B) and counts across restarts.
- Counter at 0: the base is overwritten and removed; this answer and every later one is 410 `install.base_destroyed`, and
  the base leaves `GET /bases`. `info` is `null`.
- 409 `install.not_sealed` (an Open base), 409 `install.already_unlocked`, 409 `install.unlock_busy` (an unlock of the same
  base is running; the Argon2id jobs of different bases queue, a wait over 15 s is 504 `api.timeout`).
- 403 `install.level_refused`: the main app role refuses to unlock a non-Open base (sealed or sensitive); the passphrase is
  not even read.
- A read-only open answers 403 `storage.read_only` to every write, as in "Conventions".
- The passphrase is never in a `std::string`: the server streams the body of `unlock` and `create` (cpp-httplib
  `ContentReader`, task 2.D) into a `crypto::SecureBuffer` and hands it to the handler, which reads the one member from it
  and cleanses it before it answers; `req.body` stays empty for these two routes.

**`POST /bases/{b}/open`**: opens an Open base (`kind: "open"`, level 0 or 2) of the picker; there is nothing to unlock, so there
is no passphrase (a `passphrase` member is 400 `api.bad_request`). Body optional: `{"readOnly": false}`.
- 200 `{data: base, rev}`: `locked: false`, `open: true`, `readOnly` as asked (a read-only base answers 403 `storage.read_only` to
  every write). A sensitive Open base (level 2) is then watched by the guard like an unlocked sealed one.
- 409 `install.sealed` (an encrypted base: use `unlock`), 409 `install.already_unlocked`, 409 `install.unlock_busy`,
  403 `install.level_refused` (the main app role and a level above 0), 404 `api.base_not_found`, 423 `storage.base_locked`
  (another program or window holds the base folder).
- An Open base stays open until the app ends: `lock` of it is 409 `install.not_sealed`.
- The picker lists an Open base with `open: false` until it was opened this way (or it is the base given on the command line,
  which is open from the start under its mode as id).

**`POST /bases/{b}/lock`**: no body (`{}` accepted). The base worker stops its writes, saves, then every secret is zeroed
and the memory freed. 200 `{data: base, rev}` with `locked: true`, then the event `lock` goes to every stream. The answer
carries `Clear-Site-Data: "cache", "storage"`. Lock of an already locked base is 200 (idempotent); of an Open base 409
`install.not_sealed`. If the last save fails the base is locked anyway and the answer is 500 `storage.io` (the writes
since the previous save are lost: a save follows every commit within 250 ms). After `lock`, the page drops all its state
and reloads on the picker.

**`POST /panic`**: no body; 200 `{data: {wiped: <number of bases>}, rev: 0}`. Panic is not polite: the event `wipe` goes to
every stream first, then every unlocked sensitive base is zeroed without a final save (at most the writes of the last
250 ms are lost), every sealed base is closed, and the session cookie is revoked: later calls are 401
`server.unauthorized` until the app is launched again. The page goes to `GET /neutral`, a blank static page (no cookie,
`Clear-Site-Data: "cache", "storage"`, `no-store`). What else a wipe closes (window, RAM profile directory, core process)
is task 2.D's. The same wipe runs on heartbeat loss, USB unplug, sleep, idle and signals, with no page request.

**Heartbeat.** While a sensitive base is unlocked, the page calls `POST /heartbeat` (no body, 200
`{data: {ttl: 20}, rev: 0}`) every 5 s. Unlocking a sensitive base counts as a beat. The server watchdog (scheduler,
checked every second) wipes as above when no beat came for 20 s while a sensitive base is unlocked; it is disarmed when
none is. A hidden or minimized page has its timers throttled (Chrome intensive throttling: one wake-up a minute after 5 minutes
hidden; WebKit too), so the page sends the beats from a dedicated Web Worker (a same-origin worker file, allowed by
`script-src 'self'`), whose timers are not throttled; the TTL stays 20 s. The page declares the server lost,
and wipes its own state (zero the `Uint8Array` secrets, clear the DOM, go blank), at the first of: two failed
heartbeats in a row (network error or non-2xx, so within 10 s), or no event at all on `/events` for 35 s (the server sends
`heartbeat {}` every 15 s). A lost server never reconnects by itself: the user relaunches and unlocks again.

**Events.** `lock {base}`: a base was locked (by the route, idle, or the guard); the page showing it returns to the picker.
`wipe {}`: everything sensitive is gone, no reason is sent; the page goes blank and navigates to `/neutral`. Both are
sent on the existing stream (no new stream), `lock` also after a lock requested by another page.

**`no-store`.** Every API answer is already `no-store`. In M2 the embedded assets are served `no-store` (no `ETag`, no
`no-cache`) as soon as a sensitive base is unlocked or the app was launched for one; Open-only sessions keep the `no-cache`
revalidation of M1. The page uses no `localStorage`, `sessionStorage`, IndexedDB or service worker for a sensitive base.

**Error codes** (new module `install`, `cmake/config/exceptions/install.json`, sent as `install.<snake case>`):
`InstallInvalidLevel`, `InstallInvalidAlias`, `InstallInvalidPassphrase`, `InstallWrongPassphrase`, `InstallBaseDestroyed`,
`InstallNotSealed`, `InstallSealed`, `InstallAlreadyUnlocked`, `InstallUnlockBusy`, `InstallBaseExists`, `InstallLevelRefused`.
Other codes a request of this milestone can end with: `StorageNotSealed` 409 `storage.not_sealed`, `StorageInvalidSpec` 400
`storage.invalid_spec`, `StorageTooLarge` 413 `storage.too_large`, `StorageAllocator` 500 `storage.allocator`, `CryptoOutOfMemory`
503 `crypto.out_of_memory` (the Argon2id memory could not be allocated), `CryptoAuthFailed`, `CryptoBackend`, `CryptoRandom` 500
`crypto.*`, `GuardDestroy` 500 `guard.destroy`. Every 5xx hides its detail.

**Wiring (task 2.Z).** `core::BaseOpener` implements `install::IBaseOpener` over `storage::BaseWorker` (Open bases:
`Base::create` / `BaseWorker`; sealed: `BaseWorker::createSealed` / `unseal`, `seal` on lock, `wipe` on panic) and keeps one
`core::BaseStore` per unlocked base; a locked base keeps its closed store until the opener ends, so a late request gets
`storage.base_closed`. `core::App` builds `BaseCatalog(opener, install_roots(options))` and gives it to the `Api`. The install
folder is `--bases-dir`, else the `bases` folder next to the binary when it exists (portable install), else the user data
folder (`$XDG_DATA_HOME/xnote/bases`, `~/.local/share/xnote/bases`, `%LOCALAPPDATA%\xnote\bases`); a launch without a base folder
nor `--demo` serves the picker only. `xnote <folder>` with an encrypted base lists that folder with the others (wherever it is) and
`GET /session` carries its id as `launchBase`: the picker selects it and asks its passphrase at once. With an Open base the folder
is held from the start under its mode as id, and the catalog never lists it a second time (even inside the install folder). `Api::setObserver` tells the guard (`Guard::opened(id, folder, sensitive)` for a base above
level 0, `Guard::closed(id)` after a lock); the wipe steps are `Api::wipeAll` (zero) and `Api::lockBase` (lock). `--heartbeat-ttl <s>` (2 to 600, default 20) sets the heartbeat watchdog. See also [GUARD.md](GUARD.md).

### Install, roles and settings (M3 contract)
Owners: `install/` (task 3.C: role detection, wizard, targets, settings lock), `api/` (3.C: the handlers below), `web/` (3.E),
`tty/` (3.D). Every route is under `/api/v1`, follows "Conventions" and is `no-store`. 3.D calls the same C++ services as the
handlers (never the HTTP routes): `install::Roles::detect`, `install::Targets` (folders, removable drives, binaries),
`install::Wizard` (`check`, `run` with a progress callback, `launch`), `BaseCatalog::scan`, `BaseCatalog::setListing`.

**Roles (final rule).** Detected once at launch, by `install::Roles::detect`, and fixed for the run:
1. `xnote serve` is `serve`.
2. `launcher` when `--bases-dir` is given (the app is pointed at an install: its picker, even an empty one), or a base folder is
   given on the command line, or `--demo`, or the `bases` folder next to the binary holds at least one base. The user data folder (`$XDG_DATA_HOME/xnote/bases`, `%LOCALAPPDATA%\xnote\bases`) never makes a
   launcher.
3. Otherwise `main` (a package install, a binary with no base): wizard, discovery of Open bases, migration.
**Front-end of the run** (`core/Front.hpp`, one `core::Wiring` builds the server, the API, the catalog, the wizard and the guard
for all three). `--tty` is the terminal (`--window` is then ignored, said on stderr). `xnote serve`, `--no-window` and
`--window none` print the address. Otherwise the window chain runs; with no usable backend the terminal starts when stdin and
stdout are a terminal (`xnote::tty::is_terminal`), else the address is printed. The `sensitive` flag of the chain comes from the
role: main app false (it opens Open bases only, the default browser is allowed); launcher true when the base of the command line
is sealed, when any base of the install is not Open or cannot be read, or when the install holds no base and no Open base is
given (a sealed one can be created from the picker); false when only Open bases exist; `serve` has no window. `GET /session`
says what runs: `window: {kind, name}`, `kind` = `webview`, `app`, `browser`, `tty` or `none` (the address is printed).
A browser opened on an install of Open bases stays open if the user then creates a sealed base from the picker: the creation
form tells it (known limit).

**Second launch.** One running copy per install (its install folder, or the base folder given on the command line; never
the demo, `serve` or an address-only run). `core::Handoff`:
- Everything lives in a per-user folder, not in the install (a removable drive or a shared folder is not private):
  `$XDG_RUNTIME_DIR/xnote`, else `/tmp/xnote-<uid>` on Linux, `%LOCALAPPDATA%\xnote\run` on Windows. The folder is created
  0700 and refused when it is a link, owned by someone else or open to others (then the handoff is off and the app starts
  as before).
- `<key>.lock` (key = 16 hex characters from a digest of the install path) is held for the life of the process: `flock`
  on Linux, an open with no sharing on Windows. The system frees it when the process dies, so a crash leaves nothing stale
  and two launches at the same time cannot both own it.
- `<key>.run`: `port`, `token` (32 random bytes in hex) and `pid`, mode 0600, replaced atomically once the server listens.
- A launch that finds the lock taken waits up to 5 s for the record, then `POST http://127.0.0.1:<port>/handoff` with the
  header `X-Xnote-Handoff: <token>`. The running copy compares in constant time; right token: `204`, `X-Xnote-Proof` (HKDF
  of the token) and `X-Xnote-Focused: 1|0` after `IWindow::focus()`; wrong token: `403`. The caller believes only a valid
  proof (the port may belong to anything else), and only a record that is a regular file of its own user closed to the
  others. The route does one thing, raise the window: it opens nothing and returns no data; it has no cookie, its own token.
- The caller prints `xnote already runs on this install (pid N): its window was raised.` (or `switch to it.` with a browser
  or the terminal, which cannot be raised) and exits 0; a copy that holds the lock and does not answer: exit 1.
- Not covered: two launches in the same instant that both found no lock cannot happen (the lock is taken first); a
  local attacker running as the same user can do anything the user can anyway.

`--tty` does not change the role: the TTY asks the same function. The role is also the `BaseCatalog` `mainRole` flag (the main
app opens Open bases only); the wizard still creates bases of any level (below).

`GET /session` keeps `role` (`owner`, the device role) and gains `appRole`: `"main"`, `"launcher"` or `"serve"`, and `window`:
`{kind, name}` (`kind` = `webview` / `app` / `browser` / `tty` / `none`, `name` the backend such as `webkitgtk-6.0`; the web UI treats `browser`,
`tty`, `none` as a tab of a browser). `web/demo/fake-api.js` answers the same shape.

**Portable layout** written by the wizard in the target folder (`<target>`):
```text
<target>/xnote            Linux binary (mode 0755)       when os is linux or both
<target>/xnote.exe        Windows binary                 when os is windows or both
<target>/bases/<id>/      the base (id as in "Bases, levels, lock and wipe")
```
The bases live in `<target>/bases/` (not directly next to the binaries): this is the folder `install_roots` already looks for,
and a key stays readable. A copy of the app launched from `<target>` has `appRole: "launcher"`.

**Binaries to copy.** Each package carries both: the running OS's binary and the other one as a payload. Lookup of the
payload folder, in order: the real folder of the running binary (symlinks resolved), `<it>/../lib/xnote`, `<it>/payload`.
Packages (CMake `XNOTE_PAYLOAD`, the binary of the other system, built by the first jobs of `build-packages.yml`): Linux
`<libdir>/xnote/xnote` and `<libdir>/xnote/xnote.exe` (`/usr/lib/xnote`, `/usr/lib64/xnote` on Fedora) with `<bindir>/xnote` a symlink
to the real binary; Windows `<dir>\xnote.exe` and `<dir>\payload\xnote`. A file is copied to `<name>.part`, fsynced, renamed, the folder fsynced;
an existing destination file is kept (`skipped: true`) unless `overwriteBinaries` is `true`; symbolic links are never followed.

**`GET /install`** (every role): `{data: {appRole, wizard, folder, portable, bases, binaries: {linux, windows}}, rev: 0}`.
`wizard`: `appRole` is `main`. `folder`: the install folder of the process (absolute). `portable`: it is the explicit or
next-to-the-binary one. `bases`: how many it holds. `binaries.<os>`: `true` when the wizard can copy that OS's binary (the web
disables an OS that is `false` and defaults to "both" only when both are).

**`GET /install/targets`** (main role, else 403 `install.role_refused`): the places the wizard proposes.
```text
{ "data": { "folders": [ {"path": "/home/u/xnote", "bases": 0, "exists": false, "writable": true} ],
            "removable": [ {"label": "KEY-DEMO", "device": "/dev/sdb1", "path": "/run/media/u/KEY-DEMO", "fs": "exfat",
                            "freeBytes": 15900000000, "totalBytes": 16000000000, "writable": true, "bases": 0} ],
            "default": "/home/u/xnote" }, "rev": 0 }
```
- `folders`: `~/xnote`, `~/Documents/xnote`, the user data folder, each with whether it exists, is writable (parent writable
  when it does not exist yet) and how many bases it holds. Any other absolute path may be typed.
- `removable`: Linux `/proc/self/mountinfo` joined with `/sys/block/*/removable` (and the `/run/media/$USER` mount points of
  udisks); Windows `GetLogicalDrives` + `GetDriveTypeW == DRIVE_REMOVABLE`. The wizard target on a key is `<path>/xnote` by
  default (the web builds it; the server does not add it).

**`POST /install/check`** (main role): validates the choices without writing and without any secret. Body = the one of
`POST /install` below minus `passphrase` and `duress.passphrase`, and **partial**: every member is optional and only what is sent
is checked (the web sends the target and the OS at the end of the target step, with a stand-in `name`, then everything at the
summary). Without `target`: no target check (folder, space, existing install); without `os`: the default OS; without `mode` and
`preset` together: the level and name rules are skipped; a member that is sent must be valid. `POST /install` always checks it all. 200:
`{data: {ok: true, target: <normalized absolute path>, warnings: [{code, detail}]}, rev: 0}`. `warnings.code`: `exists`
(folder already holds `n` bases), `binaries_kept` (they are there), `no_space`, `removable_slow` (key with a slow file system).
A refusal is an error (below). The web calls it at the end of the target step and again on the summary.

**`POST /install`** (main role): runs the whole wizard as a job. 202 `{data: {job: "<id>", kind: "install"}, rev: 0}`.
```text
{ "target":  { "kind": "folder" | "removable", "path": "<absolute install folder>" },
  "os": "linux" | "windows" | "both",              // default: "both" when both payloads exist, else the one that does
  "overwriteBinaries": false,
  "mode", "preset", "encrypted", "sensitive",      // as POST /bases
  "name", "owner", "alias", "theme", "displayName", "displayNameAck",
  "passphrase": "<base64>",                        // required when encrypted, streamed into a SecureBuffer (Request::secret)
  "duress": { "passphrase": "<base64>", "action": "decoy" | "wipe" },
  "maxFailures": 5 }                               // 0 = none, 1..50, default 5, sealed only
```
- Same member names, rules and errors as `POST /bases` ("Bases, levels, lock and wipe"): levels by mode, aliases, passphrase
  and duress, `maxFailures`. The wizard is the one place the main app role creates a base above level 0: it writes it, then
  **locks it at once** (sealed: saved, wiped, closed; Open: closed). Nothing is registered as open in the running process; the
  user launches the copy in `<target>` and unlocks there.
- `target.kind: "removable"` needs `path` to be on a drive of `GET /install/targets` (400 `install.invalid_target`). The path
  is absolute, normalized (no `..`), not `/` or a drive root, not a file; `<target>` and `<target>/bases` are created when
  missing (the parent must exist). Not writable: 400 `install.invalid_target`, `info.detail`.
- One job at a time: 409 `install.busy`. An OS asked whose payload is missing: 409 `install.binary_missing`
  (`info.detail` = `linux` or `windows`). Nothing is written before every check passed.
- Secrets: the passphrases stay in `SecureBuffer`s (the `Request::secret` of the route, which `Server.cpp` also streams for `POST /install`).
- A failed job removes what it wrote (copied binaries of this run, the base folder, the target if it created it).

**Progress.** The job answers `GET /jobs/{j}` and emits the event `job` on the stream (`job {id, kind, state, progress,
stage}`): `state` is `running`, `done` or `failed`; `progress` 0 to 100; `stage` one of
`folder`, `linux`, `windows`, `base`, `key`, `sync` (`linux` / `windows` only for the OSs asked, `key` only for an encrypted
base: it is the Argon2id derivation, the slow one). The last event has `state` `done` or `failed`.
```text
GET /jobs/{j} -> {data: {id, kind: "install", state, progress, stage,
                         result: null | {target, binaries: [{os, path, skipped}], base: {alias, displayName, mode, level,
                                         folder: "bases/<id>"}, launch: "<target>/xnote" | "<target>/xnote.exe"},
                         error: null | {code, message, info}}, rev: 0}
```
`launch` is the binary of the running OS (else the first copied). The `error` has the shape of "Conventions" (`info` carries
`stage` for an I/O failure, never a path or a secret). Unknown job: 404 `server.not_found`; the last install job is kept
until the app ends.

**`POST /jobs/{j}/launch`** (main role): starts the copy the finished wizard job `{j}` wrote, nothing else (the client never
sends a path). The binary is the `launch` of the job result (the running OS's), started with an argument array and no shell,
detached (Linux: its own session, no parent-death signal; Windows: its own process group, outside the Job object of the
core), stdio closed, working folder `<target>`, its own free port (`--port 0`, its own window). The main app keeps running
(the user closes it). 202 `{data: {launched: true}, rev: 0}`. 409 `install.launch_refused` when the job is not an install job,
is not `done`, or its binary is gone or is no more a regular file; 404 `server.not_found` for an unknown job; main role only,
else 403 `install.role_refused`. Launching twice starts two copies (the second one finds the first one's lock and focuses it).

**`POST /bases/scan`** (main role; the other roles 403 `install.role_refused`): body `{"path": "<absolute folder>"}`, or `{}`
for the usual places (the install folder, the user data folder, `~/xnote`, `~/Documents/xnote`, the `xnote` folder of each
removable drive). A `path` that is an install folder is searched in its `bases` folder too. Searches one level: `<path>/<folder>/` holding a base, and `<path>` itself when it is a base (the same
`install::Discovery`, symbolic links not followed, 256 bases per folder, 15 s). Every base found joins the catalog (it gets
an id) and the answer lists them: `{data: [base + {folder}], rev: 0, next: null}`, sorted by `alias`. The main app opens Open
bases only: a base above level 0 comes with `locked: true` and `refused: true` (the warning of the picker) and
`POST /bases/{b}/open` / `unlock` of it stay 403 `install.level_refused`; an Open one opens with `POST /bases/{b}/open`.
Not a folder, relative or unreadable path: 400 `install.invalid_target`. A scan never opens or decrypts a base.

**Settings lock.** The settings of an install are, per base, `alias`, `displayName` and `maxFailures` (level, mode and name
never change). They change only from the install's own place: the launcher role (or an app launched on that base), with the
base unlocked in this session, i.e. the passphrase typed when it is encrypted. The main app role, which only discovers
bases, can never change them.
```text
GET /bases/{b}/settings -> {data: {alias, displayName, maxFailures, editable, lockReason}, rev}
PUT /bases/{b}/settings   {"alias"?, "displayName"?: "<text>" | null, "displayNameAck"?: true, "maxFailures"?: 0..50}
```
- `maxFailures` 0 = no self-destruct. `GET` works on a locked base too (clear header): `editable` is `false` and `lockReason`
  one of `main_role`, `base_locked`, `not_sealed` (an Open base has no such settings), `read_only`; `editable` is `true` and
  `lockReason` `null` otherwise. The web shows the fields read-only with the reason, and unlocks them by unlocking the base
  (the usual passphrase prompt); there is no separate settings passphrase.
- `PUT` is a partial update (a missing member is unchanged; `displayName: null` removes it) over `BaseWorker::setListing`; the
  header is written with the next save (within 250 ms). 200 with the new `GET` shape; `GET /bases` shows the change at once.
  The same rules as creation: alias 1 to 48 allowed characters (400 `install.invalid_alias`), a `displayName` needs
  `displayNameAck: true` (the clear-text warning), `maxFailures` 0 to 50 (400 `storage.invalid_spec`). An alias used by
  another base of the install: 409 `install.alias_taken` (creation adds a counter, a rename never does).
- Refusals: main role 403 `install.settings_locked`; locked base 423 `api.base_locked`; read-only open 403
  `storage.read_only`; Open base 409 `install.not_sealed`; unknown base 404 `api.base_not_found`; destroyed 410
  `install.base_destroyed`.
- `GET`, `PUT /settings` of the table stay the app settings of other tasks; this section only covers the install ones.

**New codes** (`cmake/config/exceptions/install.json`): `InstallInvalidTarget` 400, `InstallRoleRefused` 403,
`InstallSettingsLocked` 403, `InstallBusy` 409, `InstallBinaryMissing` 409, `InstallLaunchRefused` 409, `InstallAliasTaken` 409, `InstallIo` 500 (wizard
copy or write failed, no detail). Existing codes keep their meaning.

**Integration (3.Z).** `Window*` and `Tty*` codes are in the table of `api/Errors.cpp` (`window.no_backend` 503, `window.sensitive_refused` 403,
`tty.no_terminal` 503, ...; they only appear at the start of the app, the web shows any `code` it knows). `--window app` on a sensitive
base is `WindowSensitiveRefused` on both systems. `WebView2Loader.dll` (Microsoft.Web.WebView2, BSD-3-Clause, pinned NuGet package
with its SHA-256 in `cmake/package/webview2_loader.cmake`) is shipped next to `xnote.exe` in the Windows packages and next to the
payload `xnote.exe` in the Linux ones; the wizard copies it beside the copied `xnote.exe` (`Payload::windowsLoader`). A built-in loader
(the registry lookup of the Evergreen runtime and `EmbeddedBrowserWebView.dll`, as `WEBVIEW_MSWEBVIEW2_BUILTIN_IMPL` does) was not
vendored: it is undocumented Microsoft API surface that cannot be tested without a real Windows, a failure would take every window
with it, and the DLL is one file the wizard copies. The terminal UI and the web UI share an unlocked encrypted base: the API registry
holds it (`Api::find`), the terminal joins it. `core::Handoff`, `core::Wiring`, `core::Front` are new in `core/`; `Server::setHandoff`,
`Api::find`, `SessionInfo::windowKind` / `windowName` are additive.

**Interface changes of phase 2** (additive): `SessionInfo::appRole`, `Wire::session`; `IBaseOpener::setListing(entry, alias,
displayName, maxFailures)` implemented in `core::BaseOpener` (a call of `BaseWorker::setListing`: one small change in
`core/`, to be agreed with its owner); `BaseCatalog::scan`, `BaseCatalog::setListing`.

### Search (M5 contract)
The full contracts are [api/M5-5A.md](api/M5-5A.md) (index, query, ranking, `GET /b/{b}/search`, status, rebuild) and
[api/M5-5B.md](api/M5-5B.md) (completion, related, classify, palette recents, cross-base search, benchmark). In short:
- One FTS5 index per base, in the base's own SQLite (migration 3), kept by `AFTER INSERT / UPDATE / DELETE` triggers on
  `records`; the FTS5 writes go through `search_queue`, flushed by the change listener of the worker after each write.
- Query in passes (title start, word, prefix, substring, glued words, typos by c2dmp and the French phonetic key), five
  tiers then BM25; highlights in UTF-16; facets by kind and tag; OR fallback flagged `orFallback`.
- Index state in every answer: `index: {state, pending, progress}`. `building` (migration 3 on a base with records, a
  rebuild) means the results come from what is indexed so far. The migration leaves the index empty and marks it; the
  worker of a writable base fills it in batches between the requests, resumable from `meta.search_rebuild` (5.Z).
- Cross-base search (`GET /search`): an Open base sees only the Open bases, a sensitive one every unlocked base; never a
  locked base; one deadline of 15 s; skipped bases with their reason.

### MCP
A second listener, off at every launch, port automatic or chosen, JSON-RPC 2.0 over streamable HTTP with a bearer
token. The tools are thin wrappers of the services; the mode filters them (a tool outside the mode does not exist).
Every write gets the given `author` and the `ai` tag in `revisions`.

## 7. Threading
| Thread | Count | Role |
|---|---|---|
| main | 1 | window event loop; in `serve` and `--tty` the signal wait or the terminal loop |
| HTTP | 1 acceptor + 4 handlers | parse, validate, post the work to the base worker, wait for its result |
| base worker | 1 per open base | owns the SQLite connection, applies writes in order, seals after commit |
| jobs | `utils::system::LoadBalancer`, 2 workers | export, import, index rebuild, link checks, previews, OSINT runs |
| KDF | 1 queue | Argon2id runs one at a time (64 MiB each) |
| scheduler | `utils::system::Scheduler` | idle lock, clipboard timers, reminders, heartbeat watchdog |
| guard | 1 | unplug, sleep (clock jump), signals: starts the wipe |

- No lock is held across I/O. Services talk to a base through its worker (message passing), never to its connection.
- Open bases add reader connections (WAL mode); sealed bases keep one in-memory connection.
- Shutdown: `std::jthread` with `std::stop_token`. A wipe sets an atomic flag every worker checks before each step.

## 8. Web UI: from `poc/` to `web/`
1. Task 1.C copies `poc/` of branch `poc` to `web/` on `main`, with its node tests; `SPEC.md` and `ARCHITECTURE.md`
   go to `docs/dev/SPEC.md` and `docs/dev/UI.md`.
2. `XN.api` wraps `fetch` (cookie, JSON, errors; server mode: `XN.remote` seals it). `XN.store` caches each kind, filled by the API and
   updated by `/events`.
3. `XN.data.get(mode)` keeps its synchronous contract on `XN.store`. The router awaits `XN.store.load(mode)` before a
   render, so the views change little.
4. Writes go through `XN.store.save(kind, record)`: optimistic update, rollback on error or conflict.
5. The simulated parts are swapped one by one for API calls, following the SPEC table (links, OSINT, archive writer,
   generator, import).
6. The fake data moves to `web/demo/`: the node tests and the `--demo` base generator use it.
7. The scenario panel and `styles.html` stay for Debug builds only (`--dev`), never in a release pack.
8. No inline script or style (CSP): task 1.C checks it.

### Embedding
`cmake/scripts/embed_assets.py` packs `web/` into one file: gzip, SHA-256 ETag and MIME type per asset. A generated
`.S` links it with `.incbin` (little compile RAM, MinGW too), a generated `.cpp` indexes it. The server sends the gzip
bytes with `Content-Encoding: gzip`. Debug builds take `--web-dir web` to serve from disk.

## 9. Platforms
| Point | Linux | Windows |
|---|---|---|
| link | releases: static except glibc (`XNOTE_PORTABLE` + static deps, `scripts/portable.sh`) | fully static (`-static`) |
| window | WebKitGTK 4.1 / 6.0 by `dlopen`, ephemeral context | WebView2 (webview), InPrivate mode |
| window chain | `window::Window.hpp`: `--window auto` = webview, Chromium-like `--app`, default browser (never when `sensitive`: `IWindow::leavesTraces`), else none (`serve` / `--tty`). Candidates: `window/linux/Candidates.cpp`, `window/windows/Candidates.cpp` | same |
| Chromium `--app` | `Chromium.hpp`: `RamProfile` under `profile_root()`, argument array without shell, `ChildProcess` tied to the core | same, profile refused for a sensitive base |
| RAM profile fallback | `--user-data-dir` in `$XDG_RUNTIME_DIR` or `/dev/shm` | temp folder wiped on close; refused for a sensitive base |
| memory lock | `mlock`, `MADV_DONTDUMP`, `PR_SET_DUMPABLE` | `VirtualLock`, WER exclusion |
| unplug / sleep | mount gone (`/proc/self/mountinfo`), clock jump | `WM_DEVICECHANGE`, `WM_POWERBROADCAST` |
| children | `PR_SET_PDEATHSIG` | Job object |
