# xnote POC - specification

Decisions taken with the user (2026-12-02, clarify + ideation rounds). The POC is a **clickable HTML mockup** to judge the
global style, the screens and the flows quickly: no real server, no real crypto, every behavior simulated on fake data.

## Rules for the POC work
- Branch `poc` of `TsukiNi22/xnote`, folder `poc/`; commit and push allowed on this branch only (user's `/full-permission`).
- `poc/index.html` opens directly (`file://`): self-contained, no CDN, no web font, no network call (a few local `.js` /
  `.css` files next to it are fine).
- **Fake data only, invented and neutral** (fictional people / companies / places). Never reuse any data of a USB key or of
  the older QuickN app, not even a name.
- UI in English and French (switch), light and dark themes.
- **3 styles to compare** (a switch in the POC): `html-style` (the user's style, skills `html-style` / `better-html-style`,
  like the docs of the other x apps), a dense investigation-tool style, a clean Notion / Obsidian-like style.

## Product decisions
| Topic | Decision |
|---|---|
| Binaries | one per OS at the install root: `xnote` (ELF) + `xnote.exe`; the installer asks Linux / Windows / both (default both). Static, no `.so` to ship (Linux: only the system glibc) |
| UI | web UI embedded in the binary, served by it. Window, first available: system webview (WebView2 / WebKitGTK) -> Chromium / Edge `--app` with a temporary profile in RAM, wiped on close -> default browser (never for a sensitive base) -> `--tty` / server only. Same UI on LAN / Tailscale / phone |
| Launch kinds | GUI (default), `--tty` (forced, limited but as complete as possible), `serve` (no window: localhost / LAN / Tailscale / other, discouraged) |
| One binary, several roles | the launch context decides. Next to bases: base picker / open. Without bases (ex: installed by dnf) = **main app**: install wizard, find bases on the system or in a folder (opens only Open bases, refuses encrypted / sensitive ones with a warning), migration |
| Install layout | binaries at the root, one base per sub-folder; picker at launch when several (switch between bases inside the app); a single base opens directly |
| Storage | SQLite compiled in, one file per base. An encrypted base is decrypted only in RAM and saved encrypted at once (atomic), never in clear on disk. Versions like git: history, author, revert, restore, purge |
| Crypto | vetted primitives only (AES-256-GCM of libutils / OpenSSL, Argon2id KDF): no homemade crypto |
| UI languages | EN / FR |

## Modes (fixed per base after the install; changed only by a migration from the main app)
| Mode | Content |
|---|---|
| **Profiler** | entities (people, organisations, places, accounts / usernames, e-mails, phones, domains / IPs), relation graph (drag), quick switch of person; timeline by decade / year / month with the age at each date and a "go to" box (`18 ans`, `2019`, `mars 2021`); sources + reliability (URL / file / fingerprint / date; verified / probable / rumor; last change of each value and its author); Answer view (type a keyword, the answer comes at once, ready answers); one-page sheet; exports (AI compact / Markdown / PDF) |
| **Notebook** | always Open. Markdown wiki with `[[links]]`, backlinks, link graph, page templates; daily journal, tasks (due date, priority), calendar; media library (images, video, audio, GIF, PDF, 3D models glTF / OBJ / STL), bookmarks with preview, code snippets with highlighting; Notion-like tables (typed columns, filters, sorts, table / cards / kanban views) |
| **Vault** | encrypted at least (Restricted by default). Accounts (site, login, password, URL, recovery codes), TOTP 2FA codes, password / passphrase generator, strength and reuse; API keys (service, scope, created / expiry, rotation reminder, expired ones highlighted, last use); secure copy (masked, reveal while held, clipboard cleared after N s, per-entry expiry, lock after inactivity); documents, SSH / GPG keys, seed phrases, cards, Wi-Fi, secure notes; import / export KeePass `.kdbx`, Bitwarden, CSV |

Viewers in every mode: PDF, video, audio, GIF / images, 3D models, links (below).

## Levels
- Presets **Open** (not encrypted, not sensitive) / **Restricted** (encrypted + sensitive) / **Custom** (two switches:
  encrypted, sensitive). Notebook = Open only; Vault = encrypted at least; Profiler = any.
- **Sensitive** (no trace): everything in RAM; decrypted bytes overwritten with zeros **by xnote itself** (non-elidable
  zeroing) as soon as they are re-encrypted / hidden, never left to the OS; memory locked (no swap), no core dump; decrypted
  data never written to disk (flash wear leveling makes an overwrite unreliable); in the page, secrets in `Uint8Array`
  zeroed after use, no browser storage, `no-store`.
- Wipe on: USB key unplugged, server lost (page heartbeat), **panic key** (Esc x3: wipe + close + neutral page), screen lock /
  sleep / hibernation / N minutes idle.
- **Duress passphrase**: opens a credible decoy base, or wipes the real one.
- **Self-destruct after N failures**: default 5, set at install, changeable only once the base is decrypted.
- The main app refuses to open a sensitive base; the MCP tells the AI to keep nothing in memory and to remove it afterwards.
- Picker: a Restricted base is listed **locked** under a short generated alias (themes: animals, objects, plants,
  minerals...; duplicates `Otter`, `Otter (2)`), or under a custom display name stored in clear: its own setup field, clearly
  apart from the real name, with a visible warning that it is readable without the passphrase. The real name stays encrypted.

## Search
Global, typo tolerant, fast on a small CPU: libutils `c2dmp` (c2dmp-hsm) + BM25 per field + trigrams + Damerau-Levenshtein +
French phonetic key + glued words split + completion + auto classification (section suggested for a new text, TF-IDF) +
related items + spelling suggestions. Command palette (`Ctrl+K`, `/`), keyboard first (nvim-like keys optional), results
grouped by section with facets.

## Links
Cleaned reader through xnote: xnote fetches the page itself, strips scripts, pixels, ads and trackers (filter lists), shows a
reader view in a sandboxed frame and can archive it (date + fingerprint = evidence in the Profiler). Preview off by default on
a sensitive base (the site sees the IP); optional proxy (Tor / SOCKS).

## Server mode (LAN / Tailscale)
Short session code shown by xnote -> PAKE pairing -> end-to-end encryption inside the page (X25519 + ChaCha20-Poly1305, small
audited library embedded) whatever the network, no certificate warning. Page wiped when the server stops answering;
connected devices listed and revocable.

## MCP server
Off at every launch (never up by itself), enabled from the settings; port automatic or chosen. Output compact for an AI
(rtk). An endpoint the mode does not allow answers as if it did not exist (or "read-only active").

| Mode | Reads | Writes |
|---|---|---|
| `read` | yes | no |
| `append` | no | directly (warning: duplicates, no merge) |
| `propose` | no | to the inbox (validated in xnote) |
| `full-propose` | yes | to the inbox |
| `full` | yes | directly |

- Signature: an `author` argument / variable gives the name; every change coming from the MCP also gets an `ai` tag in the
  history (`Tsukini · ai`).
- Log of the AI calls; inbox to accept / edit / refuse the proposals.
- Sensitive base: a notice to the AI (keep nothing, remove it afterwards).

## Migration (main app only)
Pick an install; a matrix of the possible changes with their warnings (ex: Vault -> Notebook = decryption, passphrase and
double confirmation; Profiler -> Notebook = flattened, relations become links; impossible ones explained); automatic encrypted
backup first; dry-run report; several validations. Settings of an install change only when it is launched from its own place
(passphrase when encrypted).

## POC scope (everything below)
1. **3 modes + views + search**: every view of the table above on fake data; the search palette really works (typo
   tolerant, on the fake data).
2. **Launch / install / migration**: first launch without base -> wizard (target folder / key, OS, mode, level, name or
   alias, N failures); base picker with locked aliases; settings locked then unlocked; migration wizard with the matrix and
   the warnings.
3. **Settings**: server (localhost / LAN / Tailscale, code, devices), MCP (5 modes, port, author, notice preview, AI call
   log, inbox), Restricted protections (panic, duress, self-destruct N).
4. **Scenarios + TTY**: a panel simulating USB unplugged, server lost, sensitive base found by the main app, duress
   passphrase, N failures, incoming MCP call; a monospace preview of the same screens in `--tty`.
5. **3 styles** + light / dark + EN / FR.

## After the POC (not now)
Validation of the POC by the user, then the real C++ (`Notebook` core, embedded HTTP server, SQLite, crypto, search) in
`src/`; RAM measured on the real window; a universal APE binary is not planned.
