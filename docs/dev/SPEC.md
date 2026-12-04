# xnote - POC specification (history of the validated front-end, now `web/`)

Decisions taken with the user (2026-12-02, clarify + ideation rounds). The POC is a **clickable HTML mockup** to judge the
global style, the screens and the flows quickly: no real server, no real crypto, every behavior simulated on fake data.

## Rules for the POC work
- The POC was built on branch `poc` (folder `poc/`); the validated front-end now lives in `web/` on `main`.
- `web/index.html` opens directly (`file://`): self-contained, no CDN, no web font, no network call (a few local `.js` /
  `.css` files next to it are fine).
- **Fake data only, invented and neutral** (fictional people / companies / places). Never reuse any data of a USB key or of
  the older QuickN app, not even a name.
- UI in English and French (switch), light and dark themes.
- **One look in the app: `graphite`** (the Qt theme of xdesk / xmouse), light and dark only; there is no style switch in
  `index.html`. The **4 styles to compare** live on the separate page `styles.html` (link "Styles" in the POC bar): `graphite`,
  `console` (terminal-first), `cluster` (the xcluster web look), `ops` (dense), plus the 5 TTY styles and a **Components** tab
  that shows every shared widget live in light and dark. The look comes ONLY from the xsuite apps (never the html-style skills).

## Product decisions
| Topic | Decision |
|---|---|
| Network route | decided 2026-12-02 (user): Tor by default on every base and source; direct needs a warning, plus a validated confirmation on a sensitive or an encrypted base; a change applies at "Validate / Reload"; scripts in viewed pages off by default (JS toggle) |
| Binaries | one per OS at the install root: `xnote` (ELF) + `xnote.exe`; the installer asks Linux / Windows / both (default both). Static, no `.so` to ship (Linux: only the system glibc) |
| UI | web UI embedded in the binary, served by it. Window, first available: system webview (WebView2 / WebKitGTK) -> Chromium / Edge `--app` with a temporary profile in RAM, wiped on close -> default browser (never for a sensitive base) -> `--tty` / server only. Same UI on LAN / Tailscale / phone |
| Launch kinds | GUI (default), `--tty` (forced, limited but as complete as possible), `serve` (no window: localhost / LAN / Tailscale / other, discouraged) |
| One binary, several roles | the launch context decides. Next to bases: base picker / open. Without bases (ex: installed by dnf) = **main app**: install wizard, find bases on the system or in a folder (opens only Open bases, refuses encrypted / sensitive ones with a warning), migration |
| Install layout | binaries at the root, one base per sub-folder; picker at launch when several (switch between bases inside the app); a single base opens directly |
| Storage | SQLite compiled in, one file per base. An encrypted base is decrypted only in RAM and saved encrypted at once (atomic), never in clear on disk. Versions like git: history, author, revert, restore, purge |
| Crypto | vetted primitives only (AES-256-GCM of libutils / OpenSSL, Argon2id KDF): no homemade crypto |
| UI languages | EN / FR |
| Content languages | added in round 3: any value can hold one text per language (`{en, fr, ...}`) or be **universal** (one value for every language: media, numbers, dates, URLs). Settings give the default content language, the languages offered and the fallback; a value missing in the shown language falls back and gets a greyed **"not translated"** tag (can be turned off) |
| Author / editor | added in round 3: every edit form has an author field, default **"Anonymous"** (set in Settings, known names offered); histories show **"edited by <name> · <date>"**. MCP changes add the `ai` tag (below) |
| Read-only open | added in round 3: a base can be opened read-only from the picker (passphrase first when encrypted): a mark in the bar, every add / edit / delete refused, drag and inline edits off |

## Modes (fixed per base after the install; changed only by a migration from the main app)
| Mode | Content |
|---|---|
| **Profiler** | entities (people, organisations, places, accounts / usernames, e-mails, phones, domains / IPs), relation graph (drag), quick switch of person; timeline by decade / year / month with the age at each date and a "go to" box (`18 ans`, `2019`, `mars 2021`); sources + reliability (URL / file / fingerprint / date; verified / probable / rumor; last change of each value and its author); Answer view (type a keyword, the answer comes at once, ready answers); one-page sheet; exports (AI compact / Markdown / PDF) |
| **Notebook** | always Open. Markdown wiki with `[[links]]`, backlinks, link graph, page templates; daily journal, tasks (due date, priority), calendar; media library (images, video, audio, GIF, PDF, 3D models glTF / OBJ / STL), bookmarks with preview, code snippets with highlighting; Notion-like tables (typed columns, filters, sorts, table / cards / kanban views) |
| **Vault** | encrypted at least (Restricted by default). Accounts (site, login, password, URL, recovery codes), TOTP 2FA codes, password / passphrase generator, strength and reuse; API keys (service, scope, created / expiry, rotation reminder, expired ones highlighted, last use); secure copy (masked, reveal while held, clipboard cleared after N s, per-entry expiry, lock after inactivity); documents, SSH / GPG keys, seed phrases, cards, Wi-Fi, secure notes; import KeePass `.kdbx`, Bitwarden, CSV; export KeePass `.kdbx`, Bitwarden JSON (encrypted or clear), 1Password `.1pux` (not encrypted), Proton Pass JSON, CSV, xnote |

Viewers in every mode: PDF, video, audio, GIF / images, 3D models, links (below).

### Round 3 additions per mode
- **Profiler**
  - **person selector** in the top bar (avatar, kind, searchable list driven by the keyboard);
  - **2.5D layered graph**: one layer per kind of entity, photos or 3D models on the nodes, on the shared graph renderer
    (section "Graph renderer");
  - **timeline**: zoomable axis, lanes, clusters, brush selection, filters, grouped list and an event panel;
  - **OSINT tools page**: a catalogue with the command line of each tool, its license, its install per OS (Linux /
    Windows / macOS) and a run, linked from Lookups;
  - **person profile**: life events (multi-language), photos, links with notes, accounts, passwords and API keys masked like
    in the Vault, custom values, way of speaking, and display options for the parts shown;
  - **text style tool**: ordered rule sets (a person's way of speaking among them), an inline diff of the rewrite, and the
    reason of every hit (which rule matched); the rule sets are kept across reloads (rules: section "Text tool rules");
  - **Markdown / PDF export** fixed: autolinks, table alignment, escapes, footnotes, long tokens, light paper in both themes;
  - **archive export** through the shared dialog (below).
- **Notebook**
  - **wiki** rework: page tree, page header, table of contents, backlinks;
  - **editor completion**: `[[` pages (and `[[page#` headings), `#` tags, `@` people, `/` commands; the `/` commands also
    insert embeds in the middle of a page (media, table, ...);
  - journal, calendar (key hints for each view) and tables reworked on DOM-free logic libraries, the shared search in their
    four views;
  - **link graph** on the same graph renderer as the Profiler (section "Graph renderer"): pages, sections, tags and media.
- **Vault**
  - **notes**: plain by default, **"hidden"** (masked like a secret) as an option, still editable after they are stored;
  - **generator**: custom character sets, exclusions, minimums per set, PIN and pronounceable modes, presets, estimated
    crack times, history of the generated values; SSH keys, hashes and tokens (section "Vault generator");
  - **entry page** in two columns: fields on one side; security, history and attachments on the other;
  - export through the shared archive dialog.
- **App**
  - **base picker and launch lists** reworked: selection, details pane, search marks, full keyboard; the install wizard
    uses keyboard selection lists and radio groups;
  - **settings**: author and content languages, and a **`/` filter** over every setting;
  - **"Copy path"** replaces "Reveal folder" in the base lists (a toast confirms the copy);
  - **Import / export** view `#/app/transfer` (section "Import / export").

### Graph renderer (shared by Profiler and Notebook)
- **Layout**: a live force layout (nodes push each other away, links pull, friction) with its settings in the options
  panel: live layout on / off, strength, link distance, "gather each category", freeze / resume, re-arrange. A dragged node
  stays where it is put.
- **Views**: 3D (layers) and 2D (flat); **"categories only"** shows one node per kind with its count and the links between
  kinds, and a category opens back into its nodes. **Fullscreen** keeps the axes, the toolbar and the options next to the
  graph (`Esc` leaves it). The view **turns freely in 3D**; the axes give back the start angle (click) or the start view
  (double click).
- **Options drawer**: the options open in a drawer **beside the canvas** (left, `min(290px, 50%)` wide); the canvas keeps
  the width left, the drawer scrolls inside the canvas height and nothing below the graph moves. On a narrow graph (a phone,
  under 600 px) the drawer goes **under the canvas**, which keeps its size, and the page grows; in fullscreen there it is a
  **bottom sheet** (45 % at most, scrolling) and the canvas shrinks above it.
- **Interactions** like the `/doc` project graph: dragging the background orbits the view (pans in 2D, or with `Shift` /
  the right button), dragging a node moves it on its plane, the wheel / pinch / `+` `-` zoom; the arrows and `W` `A` `S` `D`
  move the view, `Q` / `E` move it down / up in 3D (`Shift` goes faster); `Ctrl` + arrows move the focused node; `F`
  centres on the selection, `0` fits, `R` gives the start view; `Tab` goes through the nodes, `Enter` opens, `Backspace`
  closes a category, `Esc` closes or leaves fullscreen.
- **Gesture help**: no gesture text under the graph; a **"?"** button at the end of the toolbar opens a popover (dialog,
  `Esc` closes it) with the full list of gestures and keys above.
- **No overlap**: nodes never cover each other on screen; names and plane names stay inside the canvas, clear of the nodes
  and of each other. Controls sit beside the canvas, never over the nodes.
- **Known limits**: a link line can cross a label; at 390 px wide only the selected node's name is guaranteed in the
  Profiler graph (the Notebook test still expects a name on every node shown around a page).

### Text tool rules (Profiler)
- Rules grouped **by category**, in the order they run: **correct** (spelling, near words, punctuation), **words** (word,
  regex), **style** (tone formal / casual, words per sentence, emoji none / often), **message** (greeting, paragraphs,
  hashtags, final, signature); a way of speaking adds expressions and vocabulary.
- Each rule has an **on / off switch**, a **description**, a **before -> after example** and its settings **folded**.
- **Near words** (fuzzy, c2dmp-hsm through `XN.search`): a list (**business**, **names** or a **custom** list, `word` or
  `target => replacement`), an action (**replace** or only **flag**) and a threshold (**38 %** by default); addresses,
  links, tags and file names are left alone.
- **Paragraphs** (N sentences each), **hashtags** (added at the end), **final** (no last full stop).
- **Rule sets** in **groups**, built in: general (`cleanup`, `formal`), letters (`email`, `letter`), social (`instagram`,
  `linkedin`, `chat`); a set can be created, duplicated, removed and moved to another group.

### Vault generator
- Tabs: **password** (above), **SSH key**, **hash**, **token**.
- **SSH key**: Ed25519 (default), RSA 3072 / 4096, ECDSA P-256; the public line, the **OpenSSH private key** (hidden like a
  password) and the **SHA256 fingerprint**; "Save as entry" creates an SSH key entry; the key material is wiped on leave,
  tab change and lock.
- **Hash** of a text or a local file (up to 64 MB): SHA-256 / 384 / 512 (**real**), SHA3, BLAKE2b, BLAKE3 (**simulated**,
  tagged), hex or base64; Argon2id (m = 64 MiB, t = 3, p = 4, random 16-byte salt) is **real app only**. **Chains** of 2 to
  4 steps, with honest help: a chain is not harder to reverse than its last step, no better against collisions than its first
  step, and the shortest digest sets the limit.
- **Token**: N random bytes in hex, base64 or base32.
- **Randomness**: always the OS CSPRNG (`crypto.getRandomValues` here, `getrandom(2)` in the real app). Optional **extra
  entropy** (timings only, never which key) is mixed in with **HKDF-SHA-512** and never replaces it.
- **Real app must**: ask a passphrase for every private key, apply the extra entropy to key generation too (the page cannot
  feed the browser's key generator), compute SHA3 / BLAKE2b / BLAKE3 / Argon2id for real.

### Import / export (App)
View `#/app/transfer` (export or import). The export side picks a **kind of content** (whole base, Vault, Notebook,
Profiler, settings), the base it comes from, and lists **every data format** of that kind; each one opens the shared
dialog on it ("Export as ...").

| Kind | Data formats (**R** = the POC writes a real plain file) |
|---|---|
| Whole base | xnote native `.xnote`, JSON (R), encrypted backup `.xnbak` |
| Vault | KeePass `.kdbx`, Bitwarden JSON encrypted, Bitwarden JSON (R), 1Password `.1pux`, Proton Pass JSON (R), CSV (R), xnote `.xnote` |
| Notebook | Markdown (R), HTML (R), PDF, JSON (R), Obsidian vault |
| Profiler | JSON (R), CSV (R), PDF, GraphML, GEXF, Markdown (R), AI compact `.txt` (R) |
| Settings | JSON (R) |

- **Export** goes through `XN.ui.archiveExport`. A whole-base export holds the bases of the install, their attachments and
  history (open bases only) and the settings. A locked base stays **sealed**: it goes in as its encrypted file, named only by
  its listing label, and is unlocked first when one of its contents is chosen. The Vault rows, its formats and its **double
  confirmation** of a clear export are the Vault's own, shared with this view (same rule in both places).
- **Import mirrors export**: the same kinds and data formats. A plain data file is recognised by its extension and name
  hints (`bitwarden`, `proton`, `note`, `case`, ...), an archive by its first bytes or name, and the data format can be
  corrected by hand. Then a password when the file is encrypted, a contents picker, conflicts (**keep / replace /
  rename**) and a summary. Simulated: only the name and first bytes are read, nothing is unpacked.

### Archive export (shared dialog)
One dialog for every export: the **data format** (already chosen on the page = one read-only line, never asked twice; a
list only when nothing was chosen; a format the POC cannot write is tagged **Simulated**, one that encrypts itself says so), an include list (sizes, required items), the container **plain file,
zip, 7z, tar.gz or tar.zst** (plain file = no archive, the single checked item under its own extension; offered only while
one item is checked, else zip with a note), a level, and an optional password, **with or without** for every container (an encrypted tar or
plain file, which has no encryption of its own, gets `.enc` added to its name). With a password the archive is **AES-256**, with a warning that a lost password cannot be
recovered and a hint when it is weak. Without a password the archive is **plain**, with a warning that anyone holding the
file can read it. A sensitive base refuses an export without password when the selection holds readable data; a readable format
(clear text) is a danger: warning, and two confirmations when it leaves without password. The
password is never kept after the dialog closes.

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

Built in round 3 (one engine for every search of the app, no view-local filter):
- **Ranking tiers**: exact > prefix > word > substring > c2dmp fuzzy; the words of a query are ANDed, fields are weighted,
  and a **score threshold** (0.3 in the POC) drops weak fuzzy matches. Matches are highlighted.
- **Completion like nvim** under every search field and every list / table filter: a popup, Up / Down or `Ctrl+N` /
  `Ctrl+P`, `Tab` / `Enter` to accept, `Esc` to close. A list or table filter either filters and highlights, or only
  highlights.
- **Palette**: `Ctrl+K` always opens it; results over every base, grouped, with recents and actions. **`/`** opens it too,
  unless the current view claims `/` for its own field (for example the settings filter).
- **Keyboard**: every list, table, menu, tab bar, segmented control and side navigation works with the arrows (type-ahead,
  `PageUp` / `PageDown`); menus and dialogs take and give back the focus; a skip link; the focus is kept across redraws.
- **Scroll**: the page and the inner scroll boxes keep their position on a redraw, a reload and Back.

## Links
Cleaned reader through xnote: xnote fetches the page itself, strips scripts, pixels, ads and trackers (filter lists), shows a
reader view in a sandboxed frame and can archive it (date + fingerprint = evidence in the Profiler). Preview off by default on
a sensitive base (the site sees the IP); proxy Tor by default (SOCKS optional), scripts always stripped unless the JS toggle of
Settings > Sources & network is on (off by default).

Every link of the app is one component (round 3): a **status tag** (ok, redirect, slow, gone, dead, archived), a **preview
card** on hover or focus (`Tab` or `ArrowDown` enters it), and for a dead link that has a snapshot an **Internet Archive
fallback**: the archived address is offered, and accepting it replaces the link.

## OSINT lookups (Profiler)
Decided 2026-12-02 (user request): from a seed typed in the app or from an entity (name, username, e-mail, phone, domain,
IP, place, company, image file), xnote runs open-source tools or free public APIs and brings the results back to the case.

| Seed | Built in (C++, free / keyless APIs or offline) | Optional external tool (detected on `PATH`) |
|---|---|---|
| Username | site check driven by the WhatsMyName data list (CC BY-SA 4.0) | Maigret (MIT), Sherlock (MIT) |
| E-mail | syntax + MX (DNS), Gravatar profile, HIBP breach list (only with the user's own paid key) | holehe (GPL-3.0) |
| Phone | libphonenumber rules (Apache-2.0, offline): country, type, carrier range, format | PhoneInfoga (GPL-3.0) |
| Domain / IP | RDAP (whois), DNS, crt.sh (certificates, sub-domains), Wayback CDX, Shodan InternetDB (free, non-commercial) | theHarvester (GPL-2.0), Amass (Apache-2.0), subfinder (MIT) |
| Place | Nominatim / Overpass (OpenStreetMap, ODbL, 1 request / s) | - |
| Company / person | Wikidata / Wikipedia, GLEIF (LEI), FR `recherche-entreprises.api.gouv.fr` | - |
| Image / file | metadata read offline (EXIF / GPS / dates); reverse image search only as links the user opens | ExifTool (Artistic / GPL) |
| Many at once | - | SpiderFoot (MIT), recon-ng (GPL-3.0) |

Security rules:
- **Nothing automatic**: every run is a click, after a preview of what is sent, to which service, by which route; a tool
  that works offline is badged "nothing sent". No lookup is ever started by the MCP (the AI only reads the findings).
- **Route**: Tor by default on every base (Open, Restricted, Custom), also for every source; SOCKS5 stays an option. On a
  sensitive base the lookups are off by default until enabled (a confirm). Switching to **Direct** always warns first (the
  site sees the IP address and what is sent); on a sensitive or an encrypted base the switch also needs an explicit
  confirmation in a dialog (Cancel by default, button "Validate"), and a direct run there still asks again. Back to Tor
  needs no warning. A change is shown as "route changed, reload to apply" and takes effect at the **Validate / Reload**
  button (the page is loaded again with the new route; no run starts before). Next to it, a **JS** toggle for viewed pages
  (the cleaned reader and the web page view), like the security level of Tor Browser: scripts **off by default**, a short
  warning before turning them on, a "JS off / JS on" badge in the page view. App User-Agent (`xnote`, nothing about the user), rate limits and
  the usage policy of each service respected.
- **External tools** run as a child process: argument array (no shell), only the seed in, JSON out, timeout, output size
  cap, temporary folder in RAM wiped after the run; their output is parsed, never executed. Each one shows its version,
  license and path; none is shipped inside xnote.
- **Findings inbox** (same pattern as the MCP inbox): nothing goes into the case by itself. Each finding = value + source
  (service, URL, date, SHA-256 fingerprint of the raw answer) + reliability "to verify"; accept into an existing entity /
  as a new entity / as a relation, edit, or reject. The raw answer can be kept as evidence (like an archived link).
- **Run log** (seed, tools, route, date, number of findings) stored in the base, encrypted with it; API keys too, never in
  a log or a URL.
- A legal notice on first use: public sources only, the law of the user's country (GDPR) applies to the people looked up.

## Web search (Notebook, Profiler)
A search bar built into the app for words, topics, images and places, with results turned into notes.

| Tab | Source (free, open) | Actions on a result |
|---|---|---|
| Web | the user's SearXNG instance (AGPL-3.0, JSON API; a public instance only with a warning) | open in the cleaned reader, archive, clip to a page with the source |
| Words | Wiktionary (definition, translations, etymology) | insert the definition in a page |
| Knowledge | Wikipedia / Wikidata (summary, facts box) | clip the summary, create a page or an entity |
| Images | Openverse, Wikimedia Commons (open licenses only) | save to the media library with license, author and source URL |
| Places | Nominatim / OpenStreetMap | add a point on a map of the base (pages, events, Profiler places) |
| Archive | Wayback Machine | open a past copy in the reader |

- Opened by a search page (`Notebook > Web search`, `Profiler > Web search`) and by the `Ctrl+K` palette: `?` or `web:` in
  front of the query adds a web scope under the local results. Nothing is sent while typing: only on Enter / click.
- Same route as the OSINT lookups: Tor by default on every base, SOCKS5 as an option, a guarded switch to Direct (warning,
  plus a validated confirmation on a sensitive or an encrypted base), the Validate / Reload button and the JS on / off toggle
  (off by default); same policy on a sensitive base (off by default until enabled).
- Vault: no web search. Only an optional Pwned Passwords check (k-anonymity: 5 characters of a hash sent), off by default.
- Settings > **Sources & network**: route, SearXNG URL, each source and tool on / off with its license, API keys, external
  tools found on the system, rate limits, run log.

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

## Look and focus rules (round 3)
- **Focus never resizes or clips**: one focus ring, drawn inside the element, so no card or scroll box cuts it; a focused or
  selected state changes colors, background or an inset shadow only, never a border width, padding, size or font weight
  (checked by `tests/layout.test.js`). Popovers are placed at the `body` level and kept inside the window.
- **Stepper**: the lines join the dots. **Stars**: outlined, filled gold when on (favorite, rating).
- **Top bar**: nothing overlaps in the top bar, the toolbars and the steppers, and the bar's bottom line (its border and
  accent line) stays free of any control. `tests/layout.test.js` guards it.
- **Dialogs (modals)** fit **between the top bar and the bottom bars** (POC bar and status bar), whatever the window
  height: head and **footer stay visible**, only the body scrolls. `tests/layout.test.js` guards it.
- **Components tab** of `styles.html`: every shared widget (search field, completion, palette, link, language tag,
  author field, archive dialog, graph, 3D turntable, ...) shown live, one frame per theme.

## Simulated in the mockup / done by the real app
| Feature | POC (mockup) | Real C++ app |
|---|---|---|
| Search | `XN.search` in JS on the fake data: tiers + c2dmp port, threshold 0.3 | libutils `c2dmp` + BM25, trigrams, phonetic key, glued words, classification, on the SQLite base (FTS5) |
| Links | status, preview card and archive snapshot are **fixtures**; no request is sent | xnote checks the link itself through the route (Tor by default), builds the preview, queries the Internet Archive, cleans and archives the page |
| OSINT tools | catalogue, commands and per-OS installs shown; runs and installs **simulated** (fake output, short delay) | detects the tools on `PATH`, runs them as a child process (rules of "OSINT lookups"), never installs anything by itself |
| 3D models on nodes / viewer | a **simulated** turntable | a real glTF / OBJ / STL viewer |
| Archive export | only a **zip without password** (stored, no compression, demo content) and a **plain file without password** of a format marked R in "Import / export (App)" (Vault ones with a placeholder instead of every secret) are really written; 7z, tar.gz, tar.zst, AES-256 / `.enc`, `.xnote`, `.xnbak`, `.kdbx`, `.1pux`, encrypted Bitwarden, PDF, GraphML, GEXF and Obsidian are **never written** (tagged Simulated) | writes every container and data format, AES-256 when a password is given, from the decrypted data in RAM only |
| Read-only open | a session flag in the page | the server refuses every write of that session |
| Archive import | **simulated** wizard: archive or plain data file detection (name, first bytes), data format, password, contents, conflicts, summary; nothing unpacked | unpacks, decrypts and merges with the chosen conflict rule, then a migration check |
| Vault generator | SHA-2, HKDF-SHA-512, Ed25519, RSA, ECDSA and the OpenSSH formats **real** (WebCrypto); SHA3, BLAKE2b, BLAKE3 **simulated**; no passphrase on private keys; extra entropy not applied to keys | every algorithm real (Argon2id too), a passphrase on every private key, extra entropy mixed into key generation, `getrandom(2)` |
| Author / edited by | kept in the page state | stored with each version in the base (history, blame) |
| Content languages | per-language values in the fake data | one column per language in SQLite, universal values stored once |
| Preferences, text rule sets | `localStorage` of the page | stored in the base (encrypted with it) |
| Palette recents, scroll positions | `sessionStorage` of the page | kept in RAM by the server for the session only |
| Sensitive base | flags only change what is shown (masked values, no preview) | RAM only, zeroing, wipes, no browser storage at all (section "Levels") |

> The mockup writes preferences and text rule sets to `localStorage`, and palette recents and scroll positions to
> `sessionStorage`, **even on a sensitive base**. That is accepted for a mockup only. The real app writes nothing to the
> browser storage on a sensitive base (rule of "Levels").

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
5. **`graphite`** in light / dark + EN / FR in the app; the 4 styles, the 5 TTY styles and the Components tab on
   `styles.html`.
6. **OSINT lookups + web search** (added 2026-12-02), all simulated: no network call, fixed fake answers with a short
   delay. Tool and service names are the real catalogue; every result value is invented and uses reserved ranges only
   (`*.example`, `example.org`, 192.0.2.0/24, 198.51.100.0/24, 555 numbers), and no link opens a real site. Profiler
   Lookups view + findings inbox + run log; Web search view (Notebook, Profiler) and the palette web scope; settings
   "Sources & network"; a scenario "lookup on a sensitive base"; the TTY preview of these screens.
7. **Round 3**: the shared search, completion, palette and `/` claim, keyboard and scroll; the link component; content
   languages; author and edited by; read-only open; the shared archive dialog; the per-mode additions and the look rules
   above (what is simulated: section "Simulated in the mockup / done by the real app").

## After the POC (not now)
Validation of the POC by the user, then the real C++ (`Notebook` core, embedded HTTP server, SQLite, crypto, search) in
`src/`; RAM measured on the real window; a universal APE binary is not planned.
