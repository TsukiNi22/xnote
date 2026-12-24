# xnote roadmap (real app)

From the smallest runnable app to everything in the specification (`docs/dev/SPEC.md`). Each milestone ends with a
pre-release tag, its CHANGELOG section and its doc updates. Design: [ARCHITECTURE.md](ARCHITECTURE.md); session rules:
[RULES.md](RULES.md); third-party code: [DEPENDENCIES.md](DEPENDENCIES.md).

## 1. What the CI does (read from `.github/workflows/`)
| Event | Runs |
|---|---|
| push on `main` changing code | `dispatch.yml`: unit tests (Linux Debug, Linux ASan, Windows under wine), then `build.yml` (Linux and Windows build check) |
| push changing only `*.md`, `*.txt`, `docs/**` | no dispatch (`CMakeLists.txt` and `cmake/**` always count as code); `docs.yml` copies `docs/` to `gh-pages` |
| every push on `main` | `lint.yml`: shellcheck, actionlint, xstyle |
| `[build]` in the head commit | unit tests, then `build-packages.yml`: `-pre` packages, signed and published on `gh-pages` (5 last kept); no GitHub release |
| `[release]` in the head commit | only the commented `notify-downstream` job: no effect today |
| `[ignore]` in the head commit | `dispatch.yml` skips every job |
| tag `vX.Y.Z-pre` (any `vX.Y.Z-<suffix>`) | unit tests, `build-packages.yml` (pre channel), then `release.yml`: a GitHub pre-release with the packages |
| tag `vX.Y.Z` | the same on the stable channel; never pushed by a session |

- Only the head commit message of a push is read for the keywords.
- A tag `vX.Y.Z-pre` needs `project(xnote VERSION X.Y.Z)` in `CMakeLists.txt`, or `build-packages.yml` fails.
- Its notes come from `## [vX.Y.Z-pre] - YYYY-MM-DD` in `CHANGELOG.md`, else from a non-empty `## [pre-release]`.
- Publishing on `gh-pages` needs the secrets `GPG_PRIVATE_KEY`, `GPG_KEY_ID`, `GPG_PASSPHRASE`. Without them the
  tag run fails before `release.yml`: the user sets them before the first tag.
- No tag exists on `origin` yet (`v1.0.0` is only a CHANGELOG section): `v1.1.0-pre` is the first one.

## 2. Milestones
| # | Version | Delivers | Sessions (parallel after the first task) |
|---|---|---|---|
| M1 | `v1.1.0-pre` | runnable core: open a base, serve the UI, read and write a Notebook page | 5: 1 Opus, 4 Sonnet |
| M2 | `v1.2.0-pre` | crypto, sealed bases, levels, picker, protections, static OpenSSL | 4: 2 Opus, 2 Sonnet |
| M3 | `v1.3.0-pre` | windows (WebKitGTK, WebView2, fallbacks), install wizard and roles, `--tty` | 4 Sonnet |
| M4 | `v1.4.0-pre` | Notebook complete, blobs and viewers, shared graph, languages, history | 4 Sonnet |
| M5 | `v1.5.0-pre` | search: FTS5, tiers, c2dmp, completion, palette | 2: 1 Opus, 1 Sonnet |
| M6 | `v1.6.0-pre` | Vault: entries, TOTP, reveal, real generator | 3: 1 Opus, 2 Sonnet |
| M7 | `v1.7.0-pre` | Profiler: entities, relations, timeline, sources, answers, text rules | 3 Sonnet |
| M8 | `v1.8.0-pre` | import / export of every format and container, migration | 4: 2 Opus, 2 Sonnet |
| M9 | `v1.9.0-pre` | embedded Tor, links, web search, OSINT runner | 4: 1 Opus, 3 Sonnet |
| M10 | `v1.10.0-pre` | server mode with CPace and E2E, MCP server | 3: 1 Opus, 2 Sonnet |
| M11 | `v1.11.0-pre` | portable builds, security audit, RAM measures, full docs | 4: 1 Opus, 3 Sonnet |

- Needs: M2 and M3 follow M1 in order; M4 and M5 need M1; M6, M9 and M10 need M2; M7 needs M4 (graph); M8 needs M2,
  M4, M6 and M7.
- A later milestone may start early when its needs are met; the tags stay in order.
- A fix between milestones is `vX.Y.Z-pre` with `Z + 1` (ex: `v1.3.1-pre`).
- The stable release (`v2.0.0` or the version the user picks) is the user's call, after M11.
- Low RAM: at most 4 sessions code at once, and every build goes through the queue ([RULES.md](RULES.md) section 5).
- Opus for security, formats and protocols; Sonnet for services, wiring, UI and docs.

## 3. How a milestone runs
1. Its first task (when it has one) runs alone and lands the shared contracts: interface headers, CMake lists.
2. Parallel tasks: each owns its paths (tables below) and nothing else; one session owns `web/**` per milestone.
3. Each task writes its CHANGELOG lines in `docs/dev/changes/<version>/<task>.md`, never in `CHANGELOG.md`.
4. The integration task (`.Z`, the global session or one Sonnet session) closes the milestone:
   - end-to-end check of the milestone's features on a fake base;
   - `project(xnote VERSION X.Y.Z)`, then the fragments merged into `## [vX.Y.Z-pre] - <date>` under an empty
     `## [pre-release]`, fragments deleted;
   - README (Features, Usage), docs site pages (`docs/site`, rebuilt into `docs/`), `docs/dev/*.md` when a
     contract changed;
   - commit, push, `\git tag vX.Y.Z-pre`, `\git push origin vX.Y.Z-pre`, then follow the CI to the GitHub pre-release.

Paths below are short: `storage/` means `include/xnote/storage/`, `src/xnote/storage/`, `tests/xnote/storage/`,
`cmake/sources/storage.cmake`, `cmake/tests/storage.cmake` and `cmake/config/exceptions/storage.json`.

## M1: runnable core (`v1.1.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 0.1 | CI image `ghcr.io/tsukini22/ci-web` (web tests, static deps); the other images stay unchanged | docker-image repository | the user pushes it | docker-image session |
| 1.0 | bootstrap (alone, first): CMake per module, vendored SQLite / yyjson / cpp-httplib, `core::App` and CLI, interface headers, web test job | root `CMakeLists.txt`, `tests/CMakeLists.txt`, `cmake/**`, `third_party/**`, `include/xnote/**`, `src/xnote/**`, `.github/workflows/unit-tests.yml`, `.gitignore`, `docs/dev/changes/README.md` | - | Opus |
| 1.A | storage: base folder, Open base (WAL), schema and migrations, records, revisions, revert, edges, `BaseWorker` | `storage/` | 1.0 | Opus |
| 1.B | server and API core: HTTP on 127.0.0.1, ticket and cookie, `Host` / `Origin`, CSP, router, JSON, errors, SSE, generic record routes | `server/`, `api/` | 1.0 | Sonnet |
| 1.C | web: `poc/` to `web/`, SPEC and UI docs, `XN.api`, `XN.store`, Notebook pages on the API, other views on demo data | `web/**`, `docs/dev/SPEC.md`, `docs/dev/UI.md` | - (contract: ARCHITECTURE section 6) | Sonnet |
| 1.D | assets pack (`.incbin`), `--web-dir`, run loop, browser backend (`xdg-open` / `ShellExecuteW`), `--no-window` | `ui/`, `core/`, `window/`, `cmake/scripts/embed_assets.py` | 1.0 | Sonnet |
| 1.E | Notebook pages: validation, content languages, author, `[[links]]` to edges, backlinks, `--demo` seed (fake) | `notebook/` | 1.0 | Sonnet |
| 1.F | web: the TTY and formats views read `XN.store` instead of `XN.data.get("notebook")`; calendar `events` on the API | `web/**` | 1.C | Sonnet |
| 1.Z | end-to-end test (create, read, edit a page through the API), version, CHANGELOG, README, docs, tag | `CHANGELOG.md`, `README.md`, `docs/site/**`, `docs/*.html`, `tests/e2e/**`, version line | all | global or Sonnet |

After 1.0 lands, the module folders it created belong to their task. One Opus session does 1.0, then 1.A.
1.C (Sonnet) starts at once beside 1.0. 1.B, 1.D and 1.E (Sonnet) start when 1.0 is pushed.

### Ready to dispatch now
- **1.0 bootstrap** (Opus): `cmake/sources/<module>.cmake` and `cmake/tests/<module>.cmake` for every module of
  ARCHITECTURE section 2 (empty lists allowed), included by name from the root and tests CMake.
  - Vendored `third_party/{sqlite,yyjson,httplib}` with their `cmake/deps/*.cmake`.
  - `core::App` with the CLI (`[base]`, `serve`, `--tty`, `--no-window`, `--port`, `--web-dir`, `--demo`, `--licenses`).
  - Empty-bodied interface headers (cpp-class) for `storage::Base`, `storage::Repository`, `storage::BaseWorker`,
    `server::Server`, `server::Router`, `api::Json`, `ui::Assets`.
  - The template `xnote::Notebook` moved to `xnote::notebook::Notebook`.
  - A `web-tests` job in `unit-tests.yml` (`node --test --test-concurrency=1 "web/tests/**/*.test.js"`), added by 1.C;
    it moves from `unit-tests` + `setup-node` to the `ci-web` image once 0.1 is pushed.
  - Done when Linux Debug, ASan and the Windows cross build compile, tests pass and xstyle is clean.
- **1.C web import** (Sonnet), beside 1.0:
  - `\git checkout origin/poc -- poc`, then `\git mv poc web`; `SPEC.md` and `ARCHITECTURE.md` to `docs/dev/`.
  - `XN.api` and `XN.store` (ARCHITECTURE section 8), Notebook pages wired, demo data in `web/demo/`.
  - Node tests with a fake API server; no inline script or style.
- **0.1 `ci-web` image**, made in the docker-image repository (local commit, pushed by the user).

## M2: crypto, sealed bases, levels (`v1.2.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 2.F | static deps superbuild (OpenSSL, zlib first), `scripts/deps.sh`, a `static-deps` job on `ci-web` caching `~/.cache/xnote-deps`, libutils on static OpenSSL | `cmake/deps/superbuild/**`, `scripts/deps.sh`, `.github/workflows/*` (M2 only) | 0.1 | Opus |
| 2.A | crypto: `SecureBuffer`, random, AES-256-GCM, Argon2id, HKDF, chunked envelope, hardening; RFC vectors, ASan | `crypto/` | M1 | Opus |
| 2.B | sealed base: header, two slots (duress), failure counter, memdb, zeroing allocator, atomic save | `storage/sealed/` (+ `storage/` hook) | 2.A headers | Opus |
| 2.C | picker and levels: base discovery, aliases (themes, `(2)`), display name, presets and switches, read-only, unlock and lock routes | `install/` | M1 | Sonnet |
| 2.D | guard: panic, idle, unplug, sleep jump, page heartbeat, self-destruct after N, duress action, wipe orchestration | `guard/` | 2.A headers | Opus |
| 2.E | web: picker, unlock, lock, panic `Esc` x3, neutral page, read-only mark, secrets in `Uint8Array`, heartbeat | `web/**` | 2.C routes | Sonnet |
| 2.Z | integration and tag | as 1.Z | all | global or Sonnet |

Sessions: Opus 1 does 2.F then 2.B; Opus 2 does 2.A then 2.D. Sonnet 1 does 2.C, Sonnet 2 does 2.E.

## M3: windows, install, TTY (`v1.3.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 3.A | Linux window: WebKitGTK 4.1 / 6.0 by `dlopen`, ephemeral context; Chromium-like `--app` with a RAM profile | `window/platform/linux/`, `window/Chromium.*` | M1 | Sonnet |
| 3.B | Windows window: webview + WebView2 InPrivate, Edge `--app` fallback, Job object | `window/platform/windows/` | M1 | Sonnet |
| 3.C | install wizard and roles: main app, target folder or key, both binaries, mode, level, alias, N failures, settings lock; both binaries in every package | `install/wizard/`, root CPack section, `build-packages.yml` | M2 | Sonnet |
| 3.D | `--tty`: screens on the same services (picker, unlock, pages, search, settings), the 5 TTY styles | `tty/` | M2 | Sonnet |
| 3.E | web: wizard, settings lock, window-specific bits | `web/**` | 3.C routes | Sonnet |

## M4: Notebook complete (`v1.4.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 4.A | journal, tasks (due date, priority), calendar, templates | `notebook/` | M1 | Sonnet |
| 4.B | blobs: streamed upload, `Range`, encrypted like the base; viewers vendored (PDF.js, three.js) | `storage/blobs/`, `web/vendor/**` | M2 | Sonnet |
| 4.C | Notion-like tables: typed columns, filters, sorts, table / cards / kanban data | `notebook/tables/` | M1 | Sonnet |
| 4.D | shared graph data (categories, counts), history and revert routes, purge | `graph/`, `api/history*` | M1 | Sonnet |
| 4.E | web: every Notebook view on the API, media viewers, bookmarks, snippets | `web/**` (minus `web/vendor/**`) | 4.A to 4.D | Sonnet |

## M5: search (`v1.5.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 5.A | FTS5 index kept by triggers, tiers exact > prefix > word > substring > c2dmp (0.3), BM25, trigrams, phonetic key, glued words | `search/` | M1 | Opus |
| 5.B | completion, palette and `/` scopes, cross-base scope, benchmark on 100 000 fake records | `search/complete/`, `tests/bench/**` | 5.A | Sonnet |
| 5.C | web: palette and completion on the API, client search kept for the demo | `web/**` | 5.B | 5.B session |

## M6: Vault (`v1.6.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 6.A | entries of every sub-kind, reveal and secure copy, expiry and rotation reminders, strength and reuse | `vault/` | M2 | Sonnet |
| 6.B | TOTP and the real generator: passwords, passphrases, SSH keys (OpenSSH, passphrase), hashes (SHA-3, BLAKE2b, BLAKE3, Argon2id), tokens, HKDF mixing | `vault/generator/`, `third_party/{blake3,bcrypt_pbkdf}` | 2.A | Opus |
| 6.C | web: Vault views and generator on the API | `web/**` | 6.A, 6.B | Sonnet |

## M7: Profiler (`v1.7.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 7.A | entities, relations, timeline (age at each date, "go to" parsing), sources and reliability, last change per value | `profiler/` | M4 (graph) | Sonnet |
| 7.B | Answer view, one-page sheet, text tool rules (c2dmp near words at 38 %, rule sets) | `profiler/text/`, `profiler/answer/` | 7.A headers | Sonnet |
| 7.C | web: Profiler views on the API | `web/**` | 7.A, 7.B | Sonnet |

## M8: import, export, migration (`v1.8.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 8.A | containers: plain, zip (AES-256), tar.gz, tar.zst, `.enc`, 7z with AES (own writer and reader); superbuild adds libarchive, zstd, xz | `transfer/container/`, `cmake/deps/superbuild/**` (M8 only) | M2 | Opus |
| 8.B | Vault formats: KeePass KDBX4, Bitwarden JSON (encrypted, clear), 1Password `.1pux`, Proton Pass JSON, CSV | `transfer/vault/` | 8.A, M6 | Opus |
| 8.C | other formats: xnote, JSON, `.xnbak`, Markdown, HTML, PDF, Obsidian, GraphML, GEXF, AI compact | `transfer/formats/` | 8.A, M7 | Sonnet |
| 8.D | import (inspect, detect, password, keep / replace / rename) and migration (matrix, backup, dry run, apply) | `transfer/import/`, `migration/` | 8.A | Sonnet |
| 8.E | web: transfer view, export dialog, import wizard, migration wizard on the API | `web/**` | 8.A to 8.D | 8.D session |

## M9: network (`v1.9.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 9.A | embedded Tor (`--internal-tor`, control port, bootstrap), route policy and direct-route confirmations | `net/tor/`, `net/Route.*`, superbuild (M9 only) | M2 | Opus |
| 9.B | HTTP client (SOCKS5h), links: status, preview, Internet Archive fallback, cleaned reader, tracker and ad filter | `net/http/`, `links/` | 9.A headers | Sonnet |
| 9.C | web search and OSINT runner: catalogue, `PATH` detection, runs, findings inbox, run log | `osint/`, `net/search/` | 9.A headers | Sonnet |
| 9.D | web: links, lookups, web search, "Sources & network" settings | `web/**` | 9.B, 9.C | Sonnet |

## M10: server mode and MCP (`v1.10.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 10.A | LAN / Tailscale bind, CPace pairing, XChaCha20-Poly1305 transport (C++ and page), devices, revoke, heartbeat wipe | `server/e2e/`, `web/js/core/*e2e*` | M2 | Opus |
| 10.B | MCP: JSON-RPC over HTTP, tools, 5 modes, author and `ai` tag, inbox, call log, sensitive notice | `mcp/` | M1 | Sonnet |
| 10.C | web: pairing page, devices, MCP settings, log, inbox | `web/**` (minus e2e files) | 10.A, 10.B | Sonnet |

## M11: release hardening (`v1.11.0-pre`)
| Task | Does | Owns | Needs | Model |
|---|---|---|---|---|
| 11.A | portable Linux build (old-glibc image, libutils from source), raw `xnote` and `xnote.exe` on each release | `.github/workflows/*`, docker-image repository | M10 | Sonnet |
| 11.B | security audit (`audit-security`), parser fuzzing (imports, HTTP), fixes | `audit/`, fixes by module owners | M10 | Opus |
| 11.C | RAM and speed on the real window (`benchmark`), coverage (`coverage`) | `audit/`, `tests/bench/**` | M10 | Sonnet |
| 11.D | full user docs EN / FR (`better-html-doc`), README, `THIRD_PARTY_NOTICES.md`, `xnote --licenses` | `docs/**`, `README.md`, `THIRD_PARTY_NOTICES.md` | M10 | Sonnet |
