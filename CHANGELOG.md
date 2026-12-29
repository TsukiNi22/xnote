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

## [v1.11.0] - unreleased

### Added
- `cli`: `--completion bash|zsh|fish` prints the completion script of the shell

### Changed
- `build`: libx 0.8 is required (AES-256-GCM, private folder check, tool processes, installer)
- `windows`: OSINT programs run in a private folder wiped after the run, as on Linux
- `windows`: `setup.exe` is made by libx: it refuses a folder holding other files, does not stop a running xnote, and an update removes the files of the former version

### Fixed
- `web`: a change the server did not confirm is kept and sent again, and "saved" is said only after its answer; a refused change shows its text to copy
- `web`: a page changed on another device while it was being edited is no longer overwritten without asking
- `storage`: a change to a sealed base is answered once it is on disk; while the disk refuses it, writes are refused
- `tty`: a long paste and the Tab key keep every character; "saved" is said once the page is on disk; a text that could not be saved, or whose page changed elsewhere, stays in the editor
- `web`: the follow-up of an install ends when the app no longer knows it, instead of waiting forever
- `web`: on a phone, the filters of tasks and media, the journal and the text tools no longer widen the page; small controls are at least 24 px
- `tty`: the help key stays in the key bar of a narrow terminal; the list of bases no longer says "open" twice
- `web`: a long task title wraps instead of pushing priority and due date off a phone; the task boxes of a page have a name for screen readers
- `tty`: "Esc back" stays in the key bar at 40 columns; the French settings no longer cut the label of the web address
- `tty`: the web address of the settings is shown whole on a narrow terminal; the help no longer splits a key from what it does
- `web`: on a phone, a long card title is no longer squeezed by the buttons beside it
- `web`: on a real server, the application menu, the base switcher and the command palette lead to its own screens
- `web`: on a real server, nothing of the demo content is shown for a base that is not loaded, nor the demo date
- `web`: the settings of a base opened from its folder no longer end in an error
- `web`: a base without any table opens, and a new table can be made

---

## [v1.11.0-pre] - 2026-12-25
First pre-release since v1.4.0-pre: it holds every change listed below, down to v1.5.0-pre (versions 1.5.0 to 1.10.0 were not published).

### Added
- `ci`: each Linux package is installed in a clean container of its distribution, started and asked for a page before anything is published
- `windows`: release files `xnote-windows-x64.zip` and `xnote-windows-x64-setup.exe` (NSIS), tested on `windows-latest` (silent install, run, uninstall) before a release; `xnote.exe` has an icon, a version resource and a UTF-8 code page (paths and arguments with accents), its console output is UTF-8; neither has `install.ps1` (per user install) in this pre-release
- `build`: portable Linux binary (`scripts/portable.sh`, `XNOTE_PORTABLE`): only the glibc of the system is left, checked down to 2.28
- `ci`: raw `xnote.exe`, and the portable `xnote` once `XNOTE_PORTABLE` is set, attached to each release
- `tests`: mutation tests of the import, URL, sealed frame and text rule parsers
- `docs`: user pages of the Vault, the Profiler, import / export, the network and the server / MCP modes (EN, FR); third-party notices of every linked library; `audit/SECURITY.md`

### Changed
- `build`: the release packages embed libx, the static dependencies and the C++ runtime
- `server`: link removal from a paired device

### Fixed
- `build`: the Linux DEB packages have their architecture (those of v1.4.0-pre have an empty one and cannot be installed)

### Security
- `server`: a paired device does not lower the protection by itself. Running tools on the host (OSINT programs, install jobs) and making the network route or its sources less private need a right given on the host, device by device, off by default; a right taken back kills the running tool
- `server`: a paired device never lowers the protection of a base: no higher self-destruct limit or none, no migration to a less protected base (403 `server.protection_host_only`); its Vault page offers no longer auto-lock; its heartbeat keeps nothing unlocked
- `server`: a paired device can never scan the folders of the host, enable the MCP server or read its token
- `server`: a paired device can no longer choose the SearXNG address (a local service of the host could be reached through it)
- `vault`: value completion no longer returns the fields of entries (TOTP seed, hidden note)
- `net`: `allowLocal` covers the called host only, not its redirects; `localhost.`, percent encoded and numeric hosts no longer pass as remote
- `transfer`: 7z and KDBX imports are bounded (items, header size, key derivations, Argon2 work)
- `server`: the limits of server mode are shown before it is turned on (web screen and `serve`)

---

## [v1.10.0-pre] - 2026-12-24
### Added
- `server`: server mode on a LAN, Tailscale or given address (`serve --lan | --tailscale | --bind`), a listener apart from the loopback one
- `server`: CPace pairing with a short code (QR code in the terminal), one sealed XChaCha20-Poly1305 tunnel, at most 8 devices, revocable
- `web`: pairing screen, requests, uploads, events and media through the tunnel, page wiped when the server is lost; settings of the server use the server
- `mcp`: MCP server on a second loopback listener, off until enabled, new bearer token at each start, web pages refused
- `mcp`: five modes (`read`, `append`, `propose`, `full-propose`, `full`), log of the AI calls, inbox of proposals applied only on the user's accept
- `history`: the writes of an AI are tagged `ai` with the author name of the settings
- `web`: MCP settings, log and inbox use the server

## [v1.9.0-pre] - 2026-12-24
### Added
- `net`: Tor, SOCKS5 or direct route for every request, with the confirmations of protected and sensitive bases; private addresses refused
- `net`: embedded Tor in static builds, run as a child of the core
- `net`: web search (SearXNG, Wiktionary, Wikipedia, Openverse, Nominatim, Wayback Machine)
- `links`: status of a link with the Internet Archive fallback, cleaned reader view without trackers
- `osint`: built-in lookups and the external tools found on `PATH`, run without a shell, each answer with its SHA-256
- `web`: web search, lookups, link checks and network settings use the server
- `deps`: libcurl, lexbor, libevent and tor pinned in the static prefix

### Changed
- `build`: libcurl and lexbor are needed by every build

### Fixed
- `web`: the Profiler of a real server was never loaded from it
- `web`: a real server showed the fixed day of the demo and simulated link states

## [v1.8.0-pre] - 2026-12-24
### Added
- `transfer`: export of a base in the formats of its mode (xnote, JSON, encrypted backup, Markdown, HTML, PDF, Obsidian, KeePass, Bitwarden, 1Password, Proton Pass, CSV, GraphML, GEXF, AI compact), as a plain file, zip, 7z, tar.gz or tar.zst, with AES-256 or a sealed file when a passphrase is given
- `transfer`: import with detection of the archive and of the format, preview of the conflicts, keep / replace / rename
- `migration`: change of mode between two bases with its warnings, its confirmations and an encrypted backup taken first
- `web`: the Import / export view works on the bases of the server
- `deps`: pugixml and md4c vendored; zstd, liblzma, libarchive and libharu pinned in the static prefix

### Changed
- `build`: zlib, libarchive, liblzma and libharu are needed by every build

## [v1.7.0-pre] - 2026-12-24
### Added
- `profiler`: entities, relations, events and sources with their checks; each attribute value keeps the date and the author of its last change
- `profiler`: "go to" a date or an age, answers to a question about an entity, one-page sheet with sources and reliability
- `profiler`: text tool: correction and style rules (fuzzy words, regex, tone, length, greeting, ways of speaking), seven built-in sets
- `graph`: the graph of a Profiler base
- `web`: the Profiler views read and write the base of the server

### Changed
- `core`: the JSON document with wiped memory moved from the Vault to the core

### Fixed
- `api`: history and search of the `events` records of a base
- `web`: the Vault views of a real server had no type icons nor folders
- `web`: a Profiler base without the demo person opens

---

## [v1.6.0-pre] - 2026-12-24
### Added
- `vault`: entries (account, TOTP, API key, document, SSH, GPG, seed, card, Wi-Fi, note) with their checks; a secret leaves the server only through reveal, never in a list, a read, a write answer or a revision
- `vault`: TOTP codes (RFC 6238), password strength and reuse, health audit with expiry and rotation
- `vault`: generator on the server: passwords, passphrases, tokens, SSH keys with a passphrase (Ed25519, RSA 3072 / 4096, ECDSA P-256) and hash chains (SHA-2, SHA-3, BLAKE2b, BLAKE3)
- `web`: the Vault views read the base of the server: secrets revealed on demand, TOTP codes, audit, SSH keys and hashes
- BLAKE3 and bcrypt_pbkdf (OpenSSH portable) in `third_party/`
- `tty`: a terminal that closes (SIGHUP) stops xnote cleanly, with the wipe of the sensitive bases

### Changed
- xnote is built on [libx](https://github.com/TsukiNi22/libx) 0.7: folders of the program and of the user, the opening of a web address and the colors of the terminal interface (the light theme now has the colors of the web one) come from it; building needs the `libx` package

## [v1.5.1-pre] - 2026-12-23
### Changed
- The `api`, `core`, `tty` and `notebook` modules are split into domain sub-folders (`include/`, `src/` and `tests/` alike), and so are the web scripts and their tests; nothing changes for the user
- Helpers written several times are shared (storage handles, full-text query pieces, text classes, request values), and the purge and index rebuild jobs use one `BackgroundJob`

### Fixed
- The time bounds of the 10 000 row table test are wider in the AddressSanitizer build, which failed the unit tests of the CI

## [v1.5.0-pre] - 2026-12-08
### Added
- `search`: full-text search of a base in the base's own SQLite (FTS5): pages, journal, tasks, calendar, bookmarks, snippets, templates, media, tables and rows, one index row per content language, deleted records left out
- `search`: typo-tolerant query in passes (title start, word and prefix, substrings and glued words, typos by c2dmp and the French phonetic key), all expansions taken from the vocabulary of the base, never from the records
- `search`: five tiers (exact, prefix, word, substring, fuzzy) ported from the web matcher, then BM25 with a bonus for the asked language; highlights in UTF-16 with snippets, facets by kind and tag, OR fallback, "did you mean" and the completion of the last word
- `storage`: migration 3 adds the index (built in the background on an existing base, see Changed); the triggers keep it in step with every write path (create, update, delete, revert, restore, batch, purge)
- `api`: `GET /b/{b}/search` (cursor pages, `group=kind`, `kinds`, `lang`), `GET /b/{b}/search/status`, `POST /b/{b}/search/rebuild` (a job with `job` events); codes `search.invalid_query`, `search.invalid_cursor` (400), `search.rebuild_busy` (409), `search.index_damaged` (503)
- `search`: completion of a word, a title, a tag, a person (human authors only), a section or a property value (`GET /b/{b}/complete`), each item with its count, its highlight ranges and its tier
- `search`: related items of a record (`GET /b/{b}/search/related`): its most telling terms against the vocabulary of the base, one FTS5 query, then a bonus for the shared tags
- `search`: section and tag proposals for a text being written (`POST /b/{b}/search/classify`), by the votes of its nearest records
- `api`: recents of the command palette (`GET` / `PUT /b/{b}/palette/recents`): 8 at most, in memory only, forgotten when the base is locked and at a panic
- `api`: search across the unlocked bases (`GET /search?from=`): the sensitivity rule of the bases (an Open base sees only the Open bases), one deadline of 15 s for the whole search, the results merged by tier then score, the skipped bases with their reason (`locked`, `timeout`, `damaged`, `closed`); a locked base is named by its alias only
- `tests`: benchmark of the search on 100 000 records (`-DBUILD_BENCH=ON`, `xnote_bench`)
- `web`: the command palette (`Ctrl+K`, `/`) searches the records of the base on the server while typing (`GET /b/{b}/search?group=kind`): one group per kind with its count, the facets as tabs (`Tab`), the highlights of the server, the "did you mean", the ghost completion (`Right`) and the "results with some of the words" note
- `web`: the palette also searches the other unlocked bases the window may see (`GET /search`), one group per base; choosing such a row says which base to open
- `web`: the recents of the palette are kept by the server for the session (`/b/{b}/palette/recents`), no longer in the browser storage of a base served by the API
- `web`: the preview of the palette shows the related records of the server (`GET /b/{b}/search/related`)
- `web`: the search fields of the wiki, journal, bookmarks, snippets and tables propose the words of the base from the server (`GET /b/{b}/complete`), with the same keys (`Up` / `Down`, `Ctrl+N` / `Ctrl+P`, `Tab` / `Enter`, `Esc`)
- `web`: `XN.searchApi`, the client of the search routes (search, cross-base, complete, related, classify, recents)
- `demo`: the fake backend serves the M5 search routes with the same shapes, limits and errors (`demo/fake-api-m5.js`), ranked by the client matcher
- `tests`: `web/tests/searchapi.test.js` (routes, palette, list filters on the API) and the palette, completion and cross-base flows of `web/tests/firefox-real.mjs` on the real binary
### Changed
- `storage`: the compaction of the purge merges the index segments before its VACUUM
- `api`: `palette`, `search` and `complete` are reserved names, refused as a kind on every record route
- `web`: the list filters of the wiki, journal, bookmarks and snippets are ranked by the server on a base served by the API; the client matcher only fills the list while the answer comes
- `web`: the client search engine (`10-search.js`, `09a-c2dmp.js`) is kept for the views, commands and settings of the palette and for the modes without an API yet (Vault, Profiler demo data)
- `storage`: migration 3 creates the search index empty and marks it to build (`meta.search_rebuild`) instead of filling it in its transaction: 2 ms at 100 000 records, where the fill took 85 s
- `storage`: the worker of a base opened for writing fills a marked index in batches of 200 records whenever no request waits; each batch is committed with its cursor, so a crash, a lock or a restart resumes where it stopped; a sealed base saves once the fill ends
- `search`: `index` of the search, completion and status answers carries `progress` (percent of the live records indexed); `state: building` means the results are partial
- `web`: the palette says when the index of the base is still being built, with its progress
- `build`: the nested builds of the `release`, `install_release` and `package_release` targets use one job per core; a bare `--parallel` was an unbounded `make -j` that ran out of memory on the CI runner (Windows MinGW build killed with 137)
### Fixed
- `api`: a change listener could still run during the end of the Api (a use after free under load); the Api now waits for it and the listener does nothing once the Api is gone
### Benchmark (Optimized build, 100 000 records, 30 runs, shared dev PC under load, `nice -n 19`)
| What | p50 ms | p95 ms |
|---|---|---|
| search: frequent word / rare word / prefix | 21.0 / 27.6 / 33.2 | 29.3 / 35.3 / 47.2 |
| search: substring / typo / tag | 73.9 / 27.1 / 33.0 | 75.3 / 31.2 / 37.6 |
| search: `group=kind` | 71.7 | 80.4 |
| complete: word / title / tag | 0.1 / 4.6 / 6.5 | 0.1 / 5.1 / 9.5 |
| complete: tag (empty), person, section, value | 165 / 56 / 56 / 61 | 241 / 68 / 62 / 77 |
| related / classify | 30.5 / 18.8 | 32.0 / 33.2 |
| write a 10 KiB page, index included / edit one word | 13.3 / 2.5 | 22.1 / 3.3 |

- Write of the 100 000 records with the index: 195 s (about 2 ms a record, batches of 1 000); whole file 339 MiB; memory peak 30 MiB.
### Known limits
- The empty tag completion, people, sections and values read the 5 000 most recent records or scan the revisions: 55 to 165 ms at 100 000 records.
- A list filter shows at most the 500 best rows of the server for a query
- A row of another base in the palette is not opened in place: the base has to be opened first
- The demo ranks with the client matcher: the order can differ from the server on big bases, the shapes and rules are the same
- While the index of a big base is being built after the upgrade, a search can miss records that are not indexed yet (the answer says so)

## [v1.4.0-pre] - 2026-12-05
### Added
- `notebook`: validators for the journal (one entry per day, the id is the date), tasks (done date, priority, page, note), calendar events (start and end day and time, kind), bookmarks (http and https only, site, `preview: null`), snippets (`syntax`) and templates (texts or language objects, `kinds`), each with content-language translations
- `notebook`: `GET /b/{b}/calendar?from=&to=` (events, tasks due and journal days of a range of 366 days at most), filters of `/b/{b}/tasks` and `/b/{b}/journal`, `POST /b/{b}/templates/{id}/use` (page or journal entry, variables `{{title}}`, `{{date}}`, `{{time}}`, `{{week}}`, `{{author}}`, dry run, append to a day), `GET /b/{b}/{kind}/{id}/backlinks`
- `notebook`: content languages and default author of a base, `GET`, `PUT /b/{b}/settings/content` (kept per base, shared by every user of the base; per-device authors come with server mode)
- `notebook`: `[[links]]` of tasks, calendar events, bookmarks and snippets, mentions of the journal and templates of pages as edges; the starter templates of a new Notebook base
- `storage`: blobs, the files of the media and documents of a base (`<base folder>/blobs/<id>`, 32 hex id, 4 GiB at most): streamed upload straight into the envelope (never the whole file in memory, no plain temporary file on a sealed base), sniffed type (png, jpeg, webp, avif, gif, mp4, webm, ogg, mov, mp3, flac, wav, m4a, opus, pdf, glTF, OBJ, STL; svg, html and scripts refused), dedup by SHA-256 (Open) or HMAC-SHA-256 (sealed), one key per blob on a sealed base, ranged reads that open only the records they cover, deletion with one overwrite pass on an encrypted or sensitive base, an orphan sweep at open
- `storage`: Padme padding of the blob files of a restricted (sensitive) sealed base, so a known file cannot be recognised by its exact size
- `storage`: the `wipe` duress answers as fast as a real unlock whatever the blobs: the folder is renamed, a new empty one is made, and the old one is overwritten and removed in the background (a crash leaves it to the next open)
- `api`: `POST /b/{b}/blobs` (raw streamed body), `GET /b/{b}/blobs/{id}` with `Range`, `If-Range`, `206`, `416`, `ETag` and `304` on an Open base and `no-store` without validators above level 0, `GET .../info`, `GET /b/{b}/blobs/usage`, `DELETE`; the `media` records check their blob and type
- `notebook`: the `media` kind (`blob`, `type`, `title`, `caption`, `tags`, `poster`, `width`, `height`, `duration`, `pages`) with its validation
- `server`: `POST /api/v1/b/{b}/blobs` reads a body of up to 4 GiB piece by piece; a body without a length is refused on the other routes
- `web`: PDF.js 6.5.438 and three.js 0.187.0 (glTF, OBJ, STL loaders, orbit controls) vendored in `web/vendor` with their licenses and the SHA-256 of each file, checked by a node test
- `notebook`: Notion-like tables as two record kinds: `tables` (typed columns, 11 types, table / cards / kanban / calendar views) and `rows` (one record per row, id `<table>.<row>`, sparse cells, 20 000 rows at most), so a table of 10 000 rows keeps small revisions and a history per row
- `notebook`: every cell is checked against its column type on every write (`notebook.table_cell`), a table write keeps its columns and their types (`notebook.table_column`), the rows are checked against the stored table
- `notebook`: server-side query of the rows (typed filters, stable sorts with empty values last, folded search words, groups and lanes, summaries, paging)
- `notebook`: bulk column changes in one transaction: type change with a dry run that counts the values lost, column delete, option rename; deleting a table deletes its rows and restoring it brings them back
- `notebook`: `relation` and `file` cells become `relation` and `file` edges (backlinks of pages and media); tables with inline rows (M1 to M3 bases) are split into row records
- `storage`: `Query::prefix`, `Repository::count` and `Repository::batch` (writes in one transaction, all or nothing, nested transactions allowed)
- `api`: codes `notebook.table_cell`, `notebook.table_column`, `notebook.table_query` (400), `notebook.table_missing` (404)
- `graph`: the shared graph data of a base, `GET /b/{b}/graph`: nodes, edges and categories with their counts, filters by category, around a node with a depth, "categories only" with categories that open back, and a limit for big bases; the Notebook providers (pages, orphans, missing pages, journal, sections, tags, media) and a generic one for every kind an edge touches (tasks, calendar, templates, bookmarks, snippets, table rows), mode-neutral so the Profiler adds its own
- `api`: history of a record (`GET .../history`, `.../history/{rev}`), revert (`POST .../revert`) that writes a new revision like git, restore of a deleted record, the trash list (`GET /b/{b}/trash`) and the purge of old revisions and of the trash (`POST /b/{b}/purge`, a job with progress events), with its plan (`POST /b/{b}/purge/plan`)
- `storage`: `History` (every edge, one revision, the trash, purge by date or by count, compaction with `VACUUM`, the backup copy), on an Open and on a sealed base; the update of a record takes an `op` so a revert is recorded as a revert
- `api`: `graph`, `trash`, `purge` and `settings` are routes of a base, no longer record kinds (400 `storage.invalid_kind`)
- `web`: `XN.api.upload` (raw body, `Content-Type` of the file, progress) and `XN.api.url`; the media library imports files (button or drop) with a progress bar per file, the errors named (type, size, busy, space, read-only), the storage used, a delete that removes the record and its blob, and a one-time notice when a duress decoy exists
- `web`: `XN.media`: viewers and players point at the blob route (`Range` served by the browser), no `blob:` URL, every element dropped at lock and wipe; the POC type `3d` is `model`
- `web`: the tables on the server: rows listed, filtered, sorted, grouped and summed by `GET /tables/{t}/rows`, one `PATCH` per cell edit, a dry run before a column type change, the bulk column routes, the `table` event
- `web`: content languages and the default author follow `GET/PUT /b/{b}/settings/content` (`XN.contentSync`); templates are used through `POST /templates/{id}/use` (page or journal entry, append to a day that exists)
- `web`: the link graph is the answer of `GET /b/{b}/graph` on the shared renderer, with the journal category
- `web`: history drawer (versions, line diff, revert) on wiki pages, snippets and journal entries; trash with restore and purge (plan, confirm, job progress) in the base settings of a real server
- `web`: `demo/fake-api-m4.js` serves the four M4 contracts (kinds and their rules, backlinks, calendar range, task and journal filters, template use, content settings, blobs, tables, graph, history, revert, trash, purge); tests `m4api`, `media`, `tables`, `content`, `templates`, `graphserver`, `history`
- `core`: the graph, history, revert, trash and purge routes (4.D) are mounted in the wiring; the purge job's blob stage calls the blob sweep of the base (`Api::sweepBlobs`), so a purge also removes the blobs no record refers to (after the 24 h grace of a fresh upload)
- `core`: the Open base of the command line and of `--demo` has its blob routes (`OpenBase` builds the `BlobService`, sweeps orphans at open); before, `/b/{b}/blobs` answered 404 there
- `web`: PDF.js draws a PDF page by page on a canvas and three.js turns a glTF / GLB, OBJ or STL model (`XN.media.renderers`, `web/js/core/09c-vendored.js`); modules load on first use from `web/vendor/`, no `blob:` URL, no eval, the worker is a file of the app; any failure shows the download fallback
- `licenses`: `xnote --licenses` lists PDF.js 6.5.438, its Foxit and Liberation fallback fonts and three.js 0.187.0
- `tests`: end to end test of the M4 routes on the real binary (`tests/e2e/M4.cpp`), `web/tests/firefox-real.mjs` (headless Firefox on the real binary and a temporary base: calendar, tasks, journal, a filtered table, PDF and 3D upload and view, graph, history, trash, purge)
### Changed
- `notebook`: a snippet's `lang` is now `syntax`; a record without `lang` takes the author language of the content settings; dates must be real days
- `server`: a `Content-Security-Policy` set by a handler is no longer replaced by the page one
- `storage`: migration 2 creates the `blobs` table
- `api`: `IRecordStore::update`, `core::BaseStore`, `api::WorkerStore`, `notebook::Notebook::update` and `storage::Repository::update` take an optional `op`; `IWorkerAccess` gives the routes the base worker behind a store
- `web`: snippets use `syntax` (not `lang`); tasks set `doneAt` when checked; the rows of a table are no longer a member of the table record; the row search and the table export of the page no longer read rows (M5 and M8)
- `notebook`: `Check::normalize` sends `media` to `Media::check` (a `blob`, a `type` and a `title` are required); the demo media get a fake blob id, their files answer 404; the demo 3D type is `model`
- `web`: the duress notice reads `duress` from `GET /b/{b}/blobs/usage` (real region only), never from the listing of the bases, which never carries it
### Fixed
- `web`: a 3D file picked in a browser has no type: the upload now declares `model/obj`, `model/stl`, `model/gltf+json` or `model/gltf-binary` from the extension (the server has no magic number for the text formats and refused them)
- `web`: records the server stores without their empty lists (`tags`, `authors`...) are loaded with empty lists (a task without a tag broke the task and wiki views)
### Known limits
- Files: the plain pieces of a blob pass through cpp-httplib string buffers on upload and download; the webview's media pipeline and PDF.js keep decoded content out of reach of xnote's zeroing (the reload on lock is the mitigation); the dates of the blob files are visible; the file sizes of an encrypted (not restricted) base are exact; flash, copy-on-write file systems and snapshots keep old blocks after an overwrite; a duress base lists the blob files of both regions in one folder
- A Notebook base is always Open: the 4.A routes are never served on a sealed base (Vault and Profiler keep their own kinds); the sealed path of the graph, history and purge routes is covered by the storage tests
- A fresh blob nobody refers to stays 24 h before a purge removes it
- PDF.js runs without the CJK maps and the WebAssembly image decoders (see `web/vendor/README.md`); decoded pages and meshes live in the page until the lock reloads it
- A row deleted in the same millisecond as its table comes back on restore of the table
- Headless checks: the 3D view falls back to a download link when the browser has no WebGL

## [v1.3.0-pre] - 2026-12-05
### Added
- `window`: the backend chain of `--window auto|webview|app|browser|none` (system webview, Chromium-like `--app`, default browser, then the address is printed); a sensitive base never gets the default browser
- `window`: a native Linux window on WebKitGTK 6.0 or 4.1 loaded with `dlopen` (nothing linked): ephemeral session without cache, cookies or storage on disk, inspector in Debug builds only, navigation limited to the origin of the core, no context menu, `close` and a wipe end the run
- `window`: Chromium-like `--app` window (`chromium`, `chromium-browser`, `google-chrome`, `brave`) with a private profile folder in `$XDG_RUNTIME_DIR` or `/dev/shm`, wiped at close, the browser dies with the core (`PR_SET_PDEATHSIG`)
- `core`: `--window` option; the window options carry the `sensitive` flag of the base
- `window`: WebView2 window on Windows through the COM API of the runtime (header `third_party/webview2`, `WebView2Loader.dll` loaded at run time from the folder of `xnote.exe`): InPrivate session, user data folder in the temp folder zeroed and removed at close (folders left by a crash are swept at the next start), no autofill and no saved password, inspector and menus in Debug builds only, navigation limited to the origin of the core, no new window and no permission, `close` and a wipe end the run
- `window`: Edge `--app` fallback on Windows (`msedge.exe` from the registry or Program Files) through the Chromium launcher, refused for a sensitive base (the temp profile is on disk)
- `window`: the child process of a window runs in a Job object with `KILL_ON_JOB_CLOSE` (it dies with the core, any way the core ends); the command line is quoted with the rules of `CommandLineToArgvW`, no shell
- `window`: `on_console_close`, a hook for the console close, logoff and shutdown events (to be wired to the core stop)
- `install`: the role of the launch is detected once (`Roles::detect`): `serve`, `launcher` (a base in the install folder, on the command line, or `--demo`) or `main` (the wizard, the discovery of Open bases); `GET /session` carries it as `appRole`
- `install`: the install wizard (`Wizard`, `Targets`): `GET /install`, `GET /install/targets` (folders and removable drives: `/proc/self/mountinfo` + `/sys/block/*/removable` and the udisks mount points on Linux, `GetDriveTypeW` on Windows), `POST /install/check` (no write, no secret) and `POST /install` (a job with SSE progress `job {id, kind, state, progress, stage}` and `GET /jobs/{j}`); it copies `xnote` and / or `xnote.exe` (`.part`, fsync, rename), creates the base of any level through the catalog, closes it at once and removes what it wrote when it fails
- `install`: `POST /jobs/{j}/launch` starts the copy a finished wizard job wrote (never a path from the client), detached, in its own session or process group
- `install`: `POST /bases/scan` searches a folder or the usual places for bases and lists them; the main app role shows the encrypted and sensitive ones as refused and never opens them
- `install`: the settings lock: `GET` and `PUT /bases/{b}/settings` rename a base (alias, display name) and change its failure limit over `BaseWorker::setListing`; editable only from the launcher role with the base unlocked (`lockReason` tells why not); level and mode never change
- `install`: codes `install.invalid_target`, `install.role_refused`, `install.settings_locked`, `install.busy`, `install.binary_missing`, `install.launch_refused`, `install.alias_taken`, `install.io`
- `build`: the packages carry both binaries (`XNOTE_PAYLOAD`): `<libdir>/xnote/xnote` and `xnote.exe` with a `bin/xnote` link on Linux, `xnote.exe` and `payload/xnote` on Windows; `build-packages.yml` builds the binary of the other system first
- `tty`: `xnote --tty`, the terminal UI on the same services as the web UI: picker (levels, locked and refused bases), unlock (passphrase typed without echo straight into a `SecureBuffer`; wrong, attempts left, destroyed, busy), Notebook pages (list, title filter, pager, create and edit), lock, settings and help, in English and French
- `tty`: the 5 TTY styles of the design (rounded, rails, powerline, plain, phosphor), 16 / 256 / true color and `NO_COLOR`, resize, UTF-8, mouse (wheel, click)
- `tty`: pages of an Open base are edited in `$VISUAL` / `$EDITOR` on a private temporary file zeroed and removed after the run; pages of an encrypted base only in the in-terminal editor, never in a file
- `tty`: the panic key (Esc x3 within 1.2 s) erases the screen and its scrollback and resets the terminal; a wipe from any guard trigger does the same and ends the UI; every key feeds the idle trigger and the loop is the heartbeat of the guard
- `tty`: Windows console support (virtual terminal processing and input, UTF-8 code page)
- `core`: `App::runTty_` starts the server and the guard beside the terminal; the settings screen shows the web address
- `doc`: `docs/dev/TTY.md`
- `web`: the app starts on the screen of its role (`appRole` of `GET /session`): the main app on a home with the install wizard and the discovery of bases, the others on the picker
- `web`: the install wizard on the real routes: folder or removable key, OS (a missing payload is disabled), mode, level with the rules of the mode, alias or display name with the clear-text warning, passphrase twice, duress, failures, a summary checked by the server, the real progress from the job events, and the launch of the new copy
- `web`: discovery of bases on the usual places or a chosen folder: Open bases open, sealed ones show the main app warning and no button
- `web`: base settings through `GET` and `PUT /bases/{b}/settings`: alias, display name and failures before self-destruct, read-only with the reason while locked or in the main app
- `web`: native window support: `document.title` is the listed name of the base, controls for a browser tab are hidden and a link never opens a tab
- `web`: the fake backend answers the install, job, scan and settings routes and the `job` events, so the demo and the tests run the wizard without the server
- `core`: the window, the terminal and the address run on one wiring (`Wiring`): the `sensitive` flag of the window chain comes from the role (main app: the default browser is allowed; launcher: refused when any base is not Open, unreadable, or the install is empty; `serve`: no window)
- `core`: with no usable window backend the terminal UI starts when stdin and stdout are a terminal, else the address is printed; `--tty` ignores `--window` (said on stderr)
- `core`: a second launch of the same install raises the window of the running copy and ends (`core::Handoff`: a lock held for the life of the process and a 0600 record in a private per-user folder, a random token, a proof, loopback only; a copy that crashed leaves nothing stale)
- `api`: `GET /session` carries `window: {kind, name}` (`webview`, `app`, `browser`, `tty`, `none`); the `Window*` and `Tty*` codes have a status in the error table (`window.no_backend`, `window.sensitive_refused`, `tty.no_terminal`...)
- `tty`: the install wizard of the main app role (folder or drive, system, mode, protection, name, passphrase twice, summary, run, launch of the copy), the discovery of a folder of bases (`d`), the listing settings of an unlocked encrypted base (listing name, display name, failure limit), and the joining of a base that the web UI unlocked (one open base for both front-ends)
- `install`: the wizard copies `WebView2Loader.dll` beside the copied `xnote.exe` when the package carries it
- `build`: the Windows packages and the Linux ones ship `WebView2Loader.dll` (pinned NuGet package, SHA-256 checked) next to `xnote.exe`; zlib is one of the static deps; `--licenses` lists the WebView2 SDK
- `doc`: user pages of the docs site (install a base, roles, the app window, the terminal UI, base settings) and reference pages (install API with the `job` event, command line), in English and French; the package layout of both binaries in Packages
- `doc`: `THIRD_PARTY_NOTICES.md` lists the WebView2 SDK header (BSD-3-Clause, `third_party/webview2`)
### Changed
- `core`: when no window backend is usable (or `--window none`), the address is printed, as with `--no-window`
- `window`: on Windows the temp folder is the root of Chromium profiles and is refused (`WindowProfileRefused`) for a sensitive base
- `core`: the main app role is wired (`BaseCatalog` main role when no base is next to the binary); the server streams the body of `POST /install` into a `SecureBuffer` like the one of `POST /bases`
- `storage`: `Peek` and `BaseEntry` carry `maxFailures` (clear part of a sealed base); `IBaseOpener::setListing` is implemented by `core::BaseOpener`
- `build`: with the static deps (`XNOTE_STATIC_DEPS`, `CI_WEB_READY`) the packages drop the `mingw64-openssl`, `libssl3` and Arch `openssl` requirements
- `web`: passphrases of the wizard are read into `Uint8Array`, zeroed once sent, when the form becomes Open or when the wizard is left
- `build`: building the packages downloads the pinned `Microsoft.Web.WebView2` NuGet package at configure time (`-DXNOTE_WEBVIEW2_LOADER=<path>` uses a local copy); zlib is a system package only with the static deps
- `core`: the web and the terminal share one open base
- `window`: `--window app` on a sensitive base is `WindowSensitiveRefused` on Windows too; the console close, logoff and shutdown end the run like Ctrl+C
- `doc`: README and the docs describe the windows, the install wizard, the roles, the settings lock, `--window`, `--tty` and the packages with both binaries
### Known limits
- Only a real Windows run can confirm the WebView2 window, Edge `--app`, the job-object kill at exit, `on_console_close` (console close, logoff, shutdown) and the breakaway of the wizard launch: they are checked under wine only
- With no webview and no Chromium / Edge a sensitive base gets the terminal UI when on a terminal, else the address (the default browser keeps traces and is never used)
- Terminal UI gaps: no search beyond the title filter, no page delete, history or links, no stored style or language, no duress passphrase, failure limit or alias in the terminal wizard
- Only the last install job is kept until the app ends
- The loader of WebView2 is a DLL next to `xnote.exe` (a built-in loader was not vendored: it cannot be tested without a real Windows); without it or without the Evergreen runtime the Windows app uses Edge `--app`, then the browser
- A browser window opened on an install of Open bases stays open if a sealed base is then created from the picker
- The handoff raises a webview or an `--app` window only where the backend can; with the browser or the terminal the second launch says to switch to the running copy

## [v1.2.0-pre] - 2026-12-05
### Added
- `crypto`: `SecureBuffer`, the only home of a secret: whole pages locked out of the swap (`mlock` / `VirtualLock`), out of the core dumps (`MADV_DONTDUMP`), zeroed by `OPENSSL_cleanse` on free, shrink and move, move only with an explicit `clone`, constant time `equals`
- `crypto`: `memory::` wipe, constant time compare, page lock and a zeroing allocator (size kept before each block, wiped on free and realloc) for the SQLite allocator of the sealed bases
- `crypto`: random bytes and unbiased numbers (`RAND_bytes`), AES-256-GCM with 96-bit random nonces (raw and sealed `nonce || cipher || tag` forms, a refused text wiped), Argon2id (RFC 9106, `EVP_KDF`, 64 MiB / t = 3 / p = 4 by default, one run at a time, limits on the parameters read from a file), HKDF-SHA-512 (and SHA-256)
- `crypto`: chunked envelope: a random stream id, then 1 MiB records `nonce || cipher || tag` with the caller AAD, the stream id, the record index and the last flag in the AAD of each record; reorder, swap between streams and truncation (at a record or inside one) are refused; streaming `EnvelopeWriter` / `EnvelopeReader` (one chunk held at most, any piece size) and one shot `envelope::seal` / `open`
- `crypto`: process hardening of a sensitive base (`hardening::hardenProcess`): core dumps off (`RLIMIT_CORE`, `PR_SET_DUMPABLE`), Windows error reporting dialogs and dumps off, lock limit raised to its maximum (soft `RLIMIT_MEMLOCK` to the hard one, Windows minimum working set)
- `crypto`: error codes `CryptoAuthFailed`, `CryptoTruncated`, `CryptoInvalidKey`, `CryptoInvalidSize`, `CryptoInvalidParameters`, `CryptoInvalidState`, `CryptoRandom`, `CryptoOutOfMemory`, `CryptoBackend`
- `build`: OpenSSL 3.2+ dependency (`cmake/deps/openssl.cmake`, `xnote::openssl`)
- `test`: published vectors in `tests/fixtures/crypto` (NIST CAVP AES-256-GCM encrypt and decrypt, RFC 9106 Argon2id, RFC 5869 HKDF-SHA-256, Wycheproof HKDF-SHA-512), tampering, wrong key, truncation, reorder, cross-stream swap, sizes 0, 1, 1 MiB and 1 MiB + 1, a reader and a writer fed in odd pieces
- `storage`: sealed bases (format version 1, `docs/dev/ARCHITECTURE.md` section 4): one file `base.xnote` with a clear listing (alias, display name, maxFailures), two key slots and two regions at a random position, Argon2id passphrase key, AES-256-GCM slots and envelope regions bound to the file (magic, version, file id, salt, Argon2id parameters, mode, level), a new region key per save, Padme padding (1 MiB at least), a keyless header check that catches damage without burning a try
- `storage`: failure counter written and flushed before the KDF (two records, a torn write keeps the previous one), self-destruct at maxFailures (both slots of every copy overwritten, the files and the folder removed), a destroy cut short ends at the next try without a KDF; with maxFailures 0 the counter is best effort, so a base on a read-only medium still opens
- `storage`: duress passphrase: `decoy` opens a base of the same mode that knows nothing of the real one, `wipe` destroys the real slot and re-seals its own as an ordinary one in the same write as a real unlock, then opens an empty base; without duress the second slot and region are random bytes of the same sizes
- `storage`: the image in memory only (`sqlite3_deserialize`, no journal or WAL on disk), atomic save (`base.xnote.tmp`, `fsync`, rename / `MoveFileExW`, folder `fsync`), 250 ms after a write on the base worker (a failed save tried again with a backoff up to 30 s; on Windows the rename tried again for 1.1 s while a reader holds the file), now on lock, never on panic; SQLite allocations through the zeroing allocator, lookaside off
- `storage`: `Base::createSealed`, `unseal`, `save`, `wipe`, `isDirty`, `setListing`, `getLevel`; `BaseWorker::createSealed`, `unseal`, `seal`, `wipe`, `setListing`; Open bases record their level in `meta`
- `storage`: error codes `StorageNotSealed`, `StorageInvalidSpec`, `StorageTooLarge`, `StorageAllocator`
- `test`: sealed round trip at sizes around the 1 MiB chunk, wrong passphrase and remaining tries, counter kept across a crash, self-destruct and a destroy cut short, decoy and wipe (flag cleared, `base.prev` patched), rename without a trace in the decoy, two valid counter records after a save, damaged header, body and truncated file, interrupted save, read-only file, worker save window, lock and panic
- `install`: the bases next to the binary and in the install folder are discovered (one level, no symlink, a real path counted once, at most 256 by folder); a base found keeps the same id until the next launch
- `install`: the levels of a base (`encrypted` 1 + `sensitive` 2: Open, Encrypted, Sensitive, Restricted) with the presets of the creation and the rule of each mode (Notebook is Open only, Vault is encrypted at least, Profiler is any level)
- `install`: a sealed base gets an alias of a theme (animals, objects, plants, minerals), `Otter`, then `Otter (2)` for a duplicate, and a random id `b-` + 12 hex digits; its real name stays encrypted, a display name in clear needs an explicit acknowledgement
- `install`: `IBaseOpener`, the interface of the sealed storage (probe, create, unlock, lock, wipe) and `BaseCatalog`, which lists, creates, unlocks and locks the bases through it; a wrong passphrase is an outcome with the attempts left, the self-destruct is a distinct outcome
- `api`: `GET /bases` lists every base found (the clear fields only for a locked one; a non-Open base of the main app carries `refused: true`), `POST /bases` creates a base, `POST /bases/{b}/unlock` and `POST /bases/{b}/lock` unlock and lock a sealed one, with the `install.*` error codes
- `api`: the passphrases of the unlock and create bodies are base64 values read straight from the `crypto::SecureBuffer` of the server into `crypto::SecureBuffer`s; the JSON parser only sees the body with them removed, and a repeated or escaped `passphrase` key is refused
- `api`: `Api::lockBase` and `Api::wipeAll` for the guard; a base found but never unlocked answers 423 `base.locked` on its routes
- `guard`: one wipe entry point (`guard::Wipe`), run once, thread safe, in a fixed order: SSE `wipe {}`, every unlocked sealed or sensitive base zeroed without a final save, the session cookies revoked, then the app closes 2 s later (the page loads `/neutral` first)
- `guard`: triggers armed while a sensitive base is unlocked, each one a small class fed by a fake clock in the tests: page heartbeat watchdog (TTL 20 s, the unlock counts as a beat), idle (15 min, wipe or lock), sleep and hibernation (boot clock minus monotonic clock), screen lock (logind `LockedHint` through libsystemd loaded at run time, the input desktop on Windows), base medium unplugged (folder gone or on another device); panic and signals wipe always
- `guard`: `guard::Destruct::shred` overwrites and removes what a self-destructed base left in its folder (the self-destruct itself and the duress `wipe` action run inside the sealed format)
- `server`: `POST /api/v1/heartbeat` (`{ttl: 20}`), `POST /api/v1/panic` (`{wiped: n}`, then 401 until the next launch, a new ticket never redeems) and `GET /neutral`, a blank page served without cookie with `Clear-Site-Data: "cache", "storage"`
- `server`: the bodies of `POST /bases` and `POST /bases/{b}/unlock` are streamed into a `crypto::SecureBuffer` (`Request::secret`, 16 KiB at most); `req.body` stays empty for them
- `ui`: the embedded assets are served `no-store`, without `ETag` or 304, once a sensitive base is unlocked
- `core`: the process is hardened at start (no core dump, no error report, a higher lock limit) in every role
- `web`: the picker of the real bases (`#/app/bases`): `displayName ?? alias`, mode, level marks, locked / open / read-only state, and the warning of a base the main application refuses
- `web`: the create form (`#/app/newbase`, `POST /bases`): mode, preset Open / Restricted / Custom with the rules of each mode, alias theme or display name with its clear-text warning and acknowledgement, passphrase and confirmation, optional duress passphrase and action, failures before self-destruct
- `web`: the unlock dialog: the passphrase goes from the field to a `Uint8Array`, is sent as base64 and zeroed at once (also when the call fails); the remaining attempts, a destroyed base, a busy unlock and the read-only open are shown
- `web`: Lock (button of the guard bar and the SSE `lock` event), panic (`Esc` three times within 1.2 s, and `POST /panic`) and the SSE `wipe`: the page zeroes its secrets, forgets the store and the data sets, clears its DOM, then reloads on the picker or goes to `/neutral`
- `web`: the heartbeat of a sensitive base: `POST /heartbeat` every 5 s from a dedicated Web Worker (`heartbeat-worker.js`, a same-origin file, no inline script); the server is lost after 2 failed beats in a row or 35 s without an event on `/events`: the page wipes its state, shows the lost screen and never reconnects by itself
- `web`: a sensitive base writes nothing to `localStorage`, `sessionStorage`, IndexedDB or the Cache API (`XN.noStorage` turns the writes of the core off)
- `web`: `demo/fake-api.js` serves `GET` and `POST /bases`, unlock (wrong, duress, destroyed, read-only), lock, panic, heartbeat and the `lock` / `wipe` events, with fake sealed bases (fake passphrase `correct horse example`)
- `test`: `web/tests/bases.test.js` covers the picker, unlock and zeroing, create, lock, panic, the heartbeat worker, the lost-server logic, the no-storage rule and the CSP rules of the new files
- `build`: static deps superbuild (`cmake/deps/superbuild`): zlib 1.4 and OpenSSL 3.5.10 LTS, pinned by SHA-256, built static for Linux x86_64 and MinGW-w64 into `~/.cache/xnote-deps/<triplet>`
- `build`: `scripts/deps.sh [linux|mingw|all]` drives it: idempotent (stamp of the superbuild files), one run at a time, prints the prefixes
- `build`: `-DXNOTE_STATIC_DEPS=ON` links the static OpenSSL (libutils included) and zlib of the prefix; `OFF` (default) keeps the system packages
- `build`: OpenSSL is built without programs, legacy provider, loadable modules or automatic `openssl.cnf`
- `ci`: `static-deps.yml` builds and caches the prefix in the `ci-web` (Linux) and `mingw64-ci-web` (MinGW) images, the release packages restore it and build with `XNOTE_STATIC_DEPS=ON` (both gated by the `CI_WEB_READY` repository variable)
- `core`: `core::BaseOpener` makes the pieces one app: Open and sealed bases are created, unlocked, locked and wiped over the storage workers, and the picker works on the real bases (`GET /bases`, `POST /bases`, `unlock`, `lock`)
- `api`: `POST /bases/{b}/open` opens an Open base (level 0 or 2) from the picker, with an optional read-only flag; an encrypted base answers `install.sealed`
- `core`: a launch without a base folder nor `--demo` serves the picker of the install; `--bases-dir <folder>` sets the install folder (default: the `bases` folder next to the binary when it exists, else the user data folder)
- `core`: `xnote <folder>` on an encrypted base opens the picker with that base selected and asks its passphrase (`GET /session` carries `launchBase`); an Open base given on the command line is listed once even when it is inside the install folder
- `core`: `--heartbeat-ttl <seconds>` (2 to 600, default 20) sets how long a sensitive base lives without a heartbeat of the page
- `guard`: the guard watches every base the picker opens or creates above level 0 and forgets it when it is locked; the wipe zeroes the unlocked bases of the catalog and the idle lock locks one
- `web`: an Open base of the picker opens through the server, with an "Open read-only" button; the window starts on the picker when no base is open
- `test`: end to end tests on the real binary: a restricted base is created, written, locked, unlocked and read back; wrong passphrases and the self-destruct (410 on that attempt, folder gone); a duress decoy; panic (SSE wipe, 401 after, `/neutral` without cookie, the app ends); heartbeat timeout wipe; an Open base opened read-only
### Changed
- `storage`: `Base::open` on a sealed base answers `StorageBaseLocked` (unseal it instead)
- `api`: a base of `GET /bases` has the shape `{id, alias, displayName, name, mode, kind, level, encrypted, sensitive, readOnly, owner, created, locked, open, refused}`; `name`, `owner` and `created` are `null` while a sealed base is locked
- `api`: HTTP statuses for the storage and crypto codes of the sealed base: `storage.not_sealed` 409, `storage.invalid_spec` 400, `storage.too_large` 413, `storage.allocator` 500, `crypto.out_of_memory` 503, `crypto.*` and `guard.destroy` 500
- `guard`: the self-destruct and the duress `wipe` action are the sealed format's alone; `guard::Destruct::shred` only removes what a destroyed base left in its folder, `Destruct::duress` and the guard `DuressAction` are gone
- `crypto`: on Windows the minimum working set is raised to 64 MiB (was 512 MiB) and a refusal of the system is not fatal
- `storage`: `Base::peek` reads what a folder shows without a lock (the meta of an Open base, the clear header of a sealed one); `Base::getOwner` and `getCreated`; `Base::create` keeps the owner
### Fixed
- `core`: `xnote <encrypted folder>` no longer stops with `storage.base_locked`; a `--base` folder inside the install folder is no longer listed twice
- `web`: the window no longer starts on a Notebook screen without data when no base is open; the create form no longer throws in Firefox (`label.control` is read-only there)
### Security
- `server`: known limit: cpp-httplib still reads the first bytes of a request through its 4 KiB socket buffer (heap, freed with the connection without being zeroed); its 16 KiB stack buffer is overwritten right after the read
### Known limits
- `crypto`: a `SecureBuffer` stays out of the swap only within the lock limit of the process (`RLIMIT_MEMLOCK`, often 8 MiB on Linux desktops and 64 KiB in containers; the minimum working set on Windows): past it the pages are still zeroed and kept out of the core dumps, but they may be swapped out (`SecureBuffer::isLocked`, `hardening::lockLimit` tell it); raise the limit (`ulimit -l`, `LimitMEMLOCK=` of systemd, `/etc/security/limits.conf`) for a large sealed base
- `storage`: on SSDs, copy-on-write file systems (btrfs, ZFS, APFS), snapshots and backups, overwritten slot bytes can survive; they still need the passphrase and the Argon2id cost
- `storage`: the counter is not authenticated: whoever can write the file can reset it or change the clear fields; it stops guessing through xnote, not on an offline copy
- `storage`: the SQLite heap of a sealed base is wiped on free but not locked against the swap (use zram or an encrypted swap)
- `storage`: two copies of a file taken at different times show which region changed; the holder of a `wipe` passphrase can read its flag offline
- `core`: `RLIMIT_MEMLOCK` (8 MiB on a desktop, 64 KiB in a container) caps the locked memory: past it the keys and the base image are still zeroed and out of core dumps but may be swapped (`hardening::lockLimit` and `SecureBuffer::isLocked` tell it); no `mlockall`
- `core`: swap: a disk swap must be encrypted (zram on Fedora is RAM only); a sensitive base is not protected from a swap that is not
- `core`: the cpp-httplib 4 KiB socket buffer may hold the first bytes of a passphrase body; it is freed with the connection without being zeroed (its 16 KiB stack buffer is zeroed after the read)
- `core`: flash wear levelling, copy-on-write file systems (btrfs) and snapshots keep old blocks: the self-destruct overwrites the key slots in place but cannot reach a copy the file system kept; the Argon2id cost is what protects an offline copy
- `core`: the failure counter is not authenticated: an attacker with a copy of the file can guess offline without a limit, only the cost of the key derivation slows them
- `core`: two copies of a sealed base taken at different times show which region changed
- `core`: a duress decoy is credible only when it is filled and used like a real base
- `core`: an Open base of level 2 is not encrypted: only the memory hardening, `no-store` and the wipes apply
- `core`: not there yet: renaming a base or changing its failure limit (`Base::setListing` is ready in storage) comes with the settings lock of task 3.C (M3)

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

[v1.5.1-pre]: https://github.com/TsukiNi22/xnote/releases/tag/v1.5.1-pre
[v1.2.0-pre]: https://github.com/TsukiNi22/xnote/releases/tag/v1.2.0-pre
[v1.1.0-pre]: https://github.com/TsukiNi22/xnote/releases/tag/v1.1.0-pre
[v1.0.0]: https://github.com/TsukiNi22/xnote/releases/tag/v1.0.0
