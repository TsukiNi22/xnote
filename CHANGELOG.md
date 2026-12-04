# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

| Scope | Content |
| ----- | ------- |
| `In Progress` | Work that hasn't been completed yet (typically listed under [pre-release]) |
| `Added`       | New features, files, or sections introduced in this release |
| `Removed`     | Existing features, files, or sections that have been deleted |
| `Changed`     | Existing features or sections that were modified (behavior, structure, or content) |
| `Fixed`       | Bugs or issues that have been resolved |

> [!NOTE]
> The `(unofficial)` version are sub-versions (typically fixes) that don't have associated tag.
> A package built at this version is not guaranteed!

---

## [pre-release] (empty)

## [v1.1.0-pre] - 2026-12-04
### Added
- `core`: `App` and its command line (`[base]`, `serve`, `--tty`, `--no-window`, `--port`, `--web-dir`, `--demo`, `--licenses`, `--version`)
- `core`: `--licenses` lists the third-party code linked in the binary
- `build`: one source list and one test list per module (`cmake/sources`, `cmake/tests`)
- `build`: vendored SQLite 3.54.1, yyjson 0.13.0 and cpp-httplib 0.69.0 (`third_party/`, `cmake/deps/`)
- `storage`, `server`, `api`, `ui`: interface headers of the M1 tasks, storage error codes
- `storage`: the base folder (`base.xnote`, `blobs/`, `.lock` with the PID and a random token, held by `flock` / a non-shared handle so a second open gets `storage.base_locked`), Open bases in SQLite WAL mode, read-only open
- `storage`: the schema in numbered migrations (`PRAGMA user_version`, one transaction each, a `base.prev` backup before migrating an older base, `storage.schema_too_new` for a newer one)
- `storage`: records keyed by kind and id (a client id kept, else a ULID), cursor pages in creation order with the change number of the base, optimistic writes on the revision read (`storage.conflict`), soft delete, a deleted id created again with its history
- `storage`: full revisions of every write with the author and the AI tag, revert (also of a deleted record), purge of the old revisions
- `storage`: edges between kind + id pairs (targets that do not exist yet allowed), backlinks
- `storage`: `BaseWorker`, the single writer thread of a base: jobs in order, results and errors through futures, the changes of each committed write to the listener, the queue emptied on stop
- `storage`: codes `storage.invalid_cursor` and `storage.io`
- `server`: the local HTTP server on `127.0.0.1` only (a random or chosen port), with the launch ticket (32 random bytes, single use, 30 s, constant-time compare) turned into an `HttpOnly`, `SameSite=Strict` session cookie
- `server`: strict `Host` and `Origin` allowlists (DNS rebinding, cross-site writes), `Sec-Fetch-Site`, method, body size (413) and `application/json` (415) checks before any route, and CSP, `nosniff`, `X-Frame-Options`, `no-referrer` and `no-store` headers on every answer, no CORS
- `server`: the router (`{name}` parts, most literal route wins, 404 and 405 with `Allow`, percent decoding once per segment) and the server-sent events stream `GET /api/v1/events` (heartbeat every 15 s, at most 3 streams, closed cleanly on stop)
- `api`: the JSON helper on yyjson (size, depth and value count limits, RFC 7386 merge patch) and the error mapping from the exception codes to the HTTP status and the wire `code`
- `api`: the generic record routes `/api/v1/b/{b}/{kind}` (list with cursor, `limit` and `fields`; create with an optional client id; read, replace, merge patch and delete with `If-Match`: 428 when missing, 409 with `info.rev` when stale), `/session`, `/bases` and the `change` events of every write, over any record store
- `docs`: ARCHITECTURE section 6 gets the wire shapes and the table of HTTP statuses and codes
- `web`: the validated POC front-end imported from the `poc` branch as `web/` (EN / FR, Graphite themes, Notebook, Profiler and Vault screens), with its node tests
- `web`: `XN.api`, the client of the JSON API (envelope, `If-Match`, errors as `XN.api.Error`, E2E hook, SSE stream), and `XN.store`, the per-kind cache with optimistic updates, rollback, conflicts and server events
- `web`: fake API backend `web/demo/fake-api.js` for `file://` pages and node tests, tests `api.test.js`, `store.test.js` and `csp.test.js`
- `ci`: `web-tests` job in `unit-tests.yml` running the web node tests
- `ui`: the web UI embedded in the binary (`web/` packed with gzip by `cmake/scripts/embed_assets.py`, linked with `.incbin`), served from memory with its MIME type, a SHA-256 `ETag` (304 on `If-None-Match`) and `Cache-Control: no-cache`
- `ui`: `--web-dir <folder>` serves the web UI from a folder at each request (development, `no-store`), refusing hidden files, `tests/`, links out of the folder and files over 32 MiB
- `window`: the `IWindow` interface for the window backends and the `Browser` backend (`xdg-open` on Linux, `ShellExecuteW` on Windows) that opens the launch URL after checking it is an http(s) address
- `core`: the run loop of the `app` and `serve` roles: start the server, open the window (or print the address with `--no-window`), wait for the window to close, Ctrl+C or SIGTERM, then stop the server cleanly
- `notebook`: validation of the pages (titles, folder, tags, authors, content languages and their translations) with limits and the `NotebookInvalid`, `NotebookLimit` and `NotebookUnknownKind` codes
- `notebook`: validation of the journal, task and calendar records, the calendar kind
- `notebook`: `[[links]]` parsed into edges, backlinks of a page (titles not resolved yet included) and `reindex`
- `notebook`: the `--demo` seed with fake data (`Demo::seed`)
- `web`: the `calendar` kind (the events of the Calendar) on `XN.api`, `XN.store` and the fake backend, next to `journal`
- `web`: `XN.store.data(mode)` and `XN.store.loadAll()`, so the app views read the store
- `web`: `csp.test.js` refuses any style attribute written as text (`cssText`, `style =`, string `style`, `<style>` element)
- `core`: the app is wired end to end: `xnote <folder>` opens a base (created as a Notebook base when the folder is missing or empty), starts its worker, mounts the API on the server and sends every committed write to the `/events` stream
- `core`: writes of the Notebook kinds (`pages`, `journal`, `tasks`, `media`, `bookmarks`, `snippets`, `tables`, `templates`, `calendar`) go through `Notebook::create`, `update` and `remove` (validation, `[[links]]` edges); the other kinds go straight to the store
- `core`: `--demo` opens a temporary Notebook base filled with fake data (`Demo::seed`), deleted when xnote stops; without a base folder nor `--demo` xnote stops with an error (the install wizard comes later)
- `api`: codes `storage.invalid_cursor` (400) and `storage.io` (500), and `notebook.invalid`, `notebook.limit`, `notebook.unknown_kind` (400), listed in ARCHITECTURE section 6
- `test`: end to end test of the real binary on a temporary base (create, read, edit with `If-Match`, list and delete a page, the event of each write, `409` on a stale revision, restart on the same base, `--demo`), Linux only
### Changed
- `notebook`: the template class is now `xnote::notebook::Notebook`, the command line moved to `core::App`
- `web`: the Notebook pages read and write through `XN.store`; the router waits for `XN.store.load(mode)` before a render
- `web`: the fake data moved to `web/demo/`; `docs/dev/SPEC.md` and `docs/dev/UI.md` come from the POC `SPEC.md` and `ARCHITECTURE.md`
- `web`: the TTY, the formats and the author source read `XN.store.data("notebook")` instead of `XN.data.get`, and no longer get `null` when the server serves the UI
- `web`: `XN.api` sends the author of a `DELETE` in the query, and the fake backend follows ARCHITECTURE section 6: error codes (`server.not_found`, `api.base_not_found`, `storage.not_found`, `storage.invalid_id`, `storage.invalid_kind`, `storage.read_only`, `api.base_locked`, `server.method_not_allowed`), `If-Match` bare or quoted (400 when malformed), merge patch, list limits and `rev`, ISO dates, `heartbeat` frames and 3 streams at most
- `docs`: `docs/dev/UI.md` points to ARCHITECTURE section 6 as the contract
- `ui`: the web UI is served by one fallback handler of the server (`Server::setFallback`) instead of one route per file; `--web-dir` still replaces the embedded pack
### Fixed
- `build`: the Windows build of the code using cpp-httplib (`WIN32_LEAN_AND_MEAN`)
- `web`: Markdown table alignment uses classes instead of an inline `style` attribute, which the CSP refuses
- `build`: `GENERATED_EXCEPTION_DIR` is set before the tests folder is added, the workaround of the `ui` tests is gone
### Removed
- `build`: the placeholder exception code `Tmp`

## v1.0.0 - 2026-12-01
### Added
- First version of `xnote` (binary), set up from [cpp_project_template](https://github.com/TsukiNi22/cpp_project_template)

[v1.1.0-pre]: https://github.com/TsukiNi22/xnote/releases/tag/v1.1.0-pre
[v1.0.0]: https://github.com/TsukiNi22/xnote/releases/tag/v1.0.0
