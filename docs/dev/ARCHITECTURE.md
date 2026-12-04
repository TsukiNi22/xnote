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
| base launcher | bases in sub-folders of the binary's folder | picker (or the single base), then the app |
| `serve` | `xnote serve [--lan \| --tailscale \| --bind <addr>]` | the server only, no window |
| `--tty` | forced, or no window backend with a terminal | terminal UI on the same services |
| internal | `xnote --internal-tor <fd>` | the embedded Tor, a child of the core |

```text
xnote (core)  HTTP 127.0.0.1:<random port>, services, open bases, workers
 |- window    in-process: WebKitGTK (Linux, dlopen) / WebView2 (Windows), on the main thread
 |            or a child: chromium / edge --app --user-data-dir=<RAM dir>, or the default browser
 |- xnote --internal-tor   child: SOCKS5 + control port on 127.0.0.1, cookie auth
 `- OSINT tools            children: argument array, no shell, timeout, output cap
```

- Children die with the core: `PR_SET_PDEATHSIG` on Linux, a Job object with `KILL_ON_JOB_CLOSE` on Windows.
- The core stops when the window closes, on `SIGINT` / `SIGTERM` / console close, or on a wipe trigger.
- One core per base folder: `<base>/.lock` holds the PID and a random token; a second launch focuses the running window.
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
| transfer | `xnote::transfer` | containers and data formats, import detection | `Base64Codec` | libarchive, liblzma, pugixml, md4c, libharu |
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
- Header: magic, format version, Argon2id salt and parameters (m = 64 MiB, t = 3, p = 4), failure counter, two key slots.
- The listing alias and the optional display name stay in clear (SPEC "Levels").
- Slots: a random 256-bit data key wrapped by the passphrase key (AES-256-GCM). The second slot is the duress one;
  when unused it holds random bytes of the same size.
- Body: the serialized SQLite database, AES-256-GCM in 1 MiB chunks (index and last flag in the AAD).
- Open: decrypt into a `SecureBuffer`, `sqlite3_deserialize` into memory. Save: `sqlite3_serialize`, encrypt, write
  `base.xnote.tmp`, flush, rename over `base.xnote` (Windows: `MoveFileExW` with `MOVEFILE_WRITE_THROUGH`).
- A save follows every committed write (coalesced over 250 ms) and every lock.
- SQLite runs with a zeroing allocator (`SQLITE_CONFIG_MALLOC`), `secure_delete = ON`, `temp_store = MEMORY`.
- Blobs: the same chunked AEAD with a per-blob key (HKDF of the data key and the blob id).

## 5. Crypto and memory
| Need | Primitive | From |
|---|---|---|
| base and blob encryption | AES-256-GCM, 96-bit random nonces | OpenSSL EVP |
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
- Server mode (LAN / Tailscale): after CPace pairing, every body is `{"e2e": "<base64 nonce + ciphertext>"}`;
  `XN.api` wraps and unwraps, the routes stay the same.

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
| base (`GET /bases`) | `{id, alias, name, mode, kind, level, owner, created, locked, open}` |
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
  `{author, ai, date, op}`. `op`: `create`, `update`, `delete`, `revert`. `kind` of a base: `open` or `sealed`; `level` 0 until M2.
- Events: `change` (above), `lock {base}`, `wipe {}`, `job {id, state, progress}`, `heartbeat {}` every 15 s. At most 3
  streams are open at once.

| Status | Code | When |
|---|---|---|
| 400 | `api.bad_request` | body not JSON or too deep, `data` missing or not an object, bad id, `If-Match`, `limit` or cursor |
| 400 | `storage.invalid_kind`, `storage.invalid_id` | kind or id refused by the storage |
| 400 | `storage.invalid_cursor` | `cursor` that is not the `next` of a previous page |
| 400 | `notebook.invalid`, `notebook.limit`, `notebook.unknown_kind` | Notebook data refused by its validation (shape, size, kind) |
| 401 | `server.unauthorized` | no valid session cookie |
| 403 | `server.bad_host`, `server.bad_origin`, `server.bad_ticket` | `Host`, `Origin` / `Sec-Fetch-Site`, launch ticket refused |
| 403 | `storage.read_only` | write on a read-only open |
| 404 | `server.not_found` | unknown route |
| 404 | `api.base_not_found` | unknown base in `/b/{b}` |
| 404 | `storage.not_found` | unknown or deleted record |
| 405 | `server.method_not_allowed` | route exists for other methods (`Allow` lists them); also `OPTIONS` and `HEAD` |
| 409 | `storage.conflict` | `If-Match` older than the record (`info.rev` = current), or the proposed id taken |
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
| `GET /session` | role, version, UI language, route, flags of the open base |
| `GET /bases`, `POST /bases` | bases of the install (alias, mode, level, locked); create one |
| `POST /bases/{b}/unlock`, `POST /bases/{b}/lock` | passphrase in a `SecureBuffer`, read-only flag; wipe and close |
| `GET /b/{b}/{kind}`, `POST /b/{b}/{kind}` | list, create |
| `GET`, `PUT`, `PATCH`, `DELETE /b/{b}/{kind}/{id}` | read, replace, merge patch, delete |
| `GET /b/{b}/{kind}/{id}/history`, `POST .../revert` | versions, revert |
| `POST /b/{b}/{kind}/{id}/reveal` | one secret field (sensitive bases), base64, `no-store` |
| `GET /b/{b}/search`, `GET /b/{b}/complete` | search tiers and c2dmp; completion |
| `GET /b/{b}/graph` | nodes, edges, categories, counts |
| `POST /b/{b}/blobs`, `GET /b/{b}/blobs/{id}` | upload (streamed); download with `Range` |
| `POST /b/{b}/export`, `GET /jobs/{j}`, `GET /jobs/{j}/file` | export job, progress, result |
| `POST /import/inspect`, `POST /import/run` | detect, list contents, conflicts; run |
| `POST /links/check`, `/links/preview`, `/links/reader` | link status, preview card, cleaned page |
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
2. `XN.api` wraps `fetch` (cookie, JSON, errors, E2E hook). `XN.store` caches each kind, filled by the API and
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
| link | static except glibc (`-static-libstdc++ -static-libgcc`, static deps) | fully static (`-static`) |
| window | WebKitGTK 4.1 / 6.0 by `dlopen`, ephemeral context | WebView2 (webview), InPrivate mode |
| RAM profile fallback | `--user-data-dir` in `$XDG_RUNTIME_DIR` or `/dev/shm` | temp folder wiped on close; refused for a sensitive base |
| memory lock | `mlock`, `MADV_DONTDUMP`, `PR_SET_DUMPABLE` | `VirtualLock`, WER exclusion |
| unplug / sleep | mount gone (`/proc/self/mountinfo`), clock jump | `WM_DEVICECHANGE`, `WM_POWERBROADCAST` |
| children | `PR_SET_PDEATHSIG` | Job object |
