# xnote - web front-end architecture

Static, no build: served by the xnote server (the JSON API of ARCHITECTURE section 6) or opened from `web/index.html`
(file://), where a fake backend stands for the server. No CDN, web font, ES module, inline script or inline style (CSP).
Every script is a classic `<script>` IIFE with `"use strict"` sharing ONE global namespace, `XN`.

## File layout

```text
web/
  index.html              script / link lists, one marked block per mode (the only shared file)
  css/                    tokens.css base.css (Graphite shell) components.css layout.css (primitives)  <mode>.css
  js/core/                00-ns .. 13-strings, 14-app (boot, always last) - do not edit without need
  demo/                   fake data of a mode (<mode>.js), fake-api.js (the backend of file:// pages and node tests)
  js/views/<mode>/        00-model.js? 01-strings.js, 02-*.js ... one file per screen
  tests/                  search.test.js (engine), layout.test.js (primitives, shell, tty), check.test.js (syntax, EN = FR strings, index.html),
                          csp.test.js, api.test.js, store.test.js; run all: node --test --test-concurrency=1 "web/tests/**/*.test.js"
```

Parallel sessions only ADD files plus ONE line per file in their own block of `index.html`.

## Add a view (screen)

1. Create `js/views/<mode>/NN-name.js` (`mode` = `profiler`, `notebook`, `vault` or `app`):

```js
(function () {
    "use strict";
    const XN = window.XN;
    const h = XN.h;
    XN.views.register("vault.entry", {
        titleKey: "vault.nav.entry", icon: "key", section: "main", order: 10,
        render: function (ctx) {
            const entry = XN.util.byId(ctx.data.entries, ctx.params[0]);
            return h("div", XN.ui.pageHeader({ title: entry.title }), h("section.card", "..."));
        },
    });
})();
```

2. Strings in `js/views/<mode>/01-strings.js` with `XN.i18n.register({ en: {...}, fr: {...} })` (both languages complete).
3. Add the `<script src>` lines to the block of the mode in `index.html` (strings first). The sidebar entry, the route
   `#/<mode>/<name>/<params...>` and the "actions" of the palette appear by themselves.

View options: `titleKey` (required), `icon`, `section` (sidebar group, `main` by default), `order`, `wide` (content up to
the full width), `layout: "full"` (no sidebar), `nav: false` (routable, not listed), `count(ctx)` (number in the sidebar).
`render(ctx)` returns a Node, an HTML string or null. `ctx` = `{route, params[], mode, data, el, local, refresh(), go(href)}`;
`ctx.local` is a per-view object that survives `refresh()` (filters, selection); `ctx.data` is the dataset of the mode.
A view must not keep its own copy of the language or theme: `refresh()` is called when they change.

## APIs

| API | Use |
|---|---|
| `XN.h("div.cls#id", attrs, ...kids)`, `XN.s(...)` | DOM / SVG builder (`onclick`, `class`, `style: {}`, `html`); arrays and null are fine as kids |
| `XN.bus.on/off/emit` | events: `pref`, `pref:<name>`, `route`, `data`, `pocbar`, `levelchange` |
| `XN.state.get/set/all/flags` | prefs (theme, lang, mode, level, custom) saved in localStorage `xnote-poc-prefs`; `flags()` -> `{encrypted, sensitive}` of the current level |
| `XN.router.href/go/replace` | `href("notebook.wiki", id)` -> `#/notebook/wiki/id` |
| `XN.views.register(id, def)` | see above; `XN.modes.register({id, titleKey, icon, defaultView, levels, defaultLevel})` for a mode |
| `XN.data.register(mode, set)` / `XN.data.get(mode)` | fake dataset of a mode (`set.base.name` is the name shown in the top bar) |
| `XN.i18n.register`, `XN.t(key, {vars})`, `XN.tn`, `XN.i18n.pick({en, fr})`, `XN.i18n.date(iso, "long")`, `XN.i18n.check()` | strings, data values with both languages, dates, missing-key report |
| `XN.search.register(mode, fn(data) -> docs)` | search provider; doc = `{id, section, title, tags[], route, icon, meta, fields: {body, alias, subtitle, heading}}` |
| `XN.palette.open()`, `XN.palette.addAction(mode, fn(query) -> [{title, icon, meta, run}])` | command palette (Ctrl+K, `/`); extra actions typed in the query |
| `XN.pocbar.add({id, order, build})` | an extra control in the POC toolbar (scenario switch, preview...) |
| `XN.ui.*` | `modal`, `confirm`, `toast`, `menu`, `seg`, `tabs`, `badge`, `chip`, `levelBadge`, `pageHeader`, `card`, `empty`, `coming`, `field` |
| `XN.icon(name)` | inline SVG icon (`XN.icons.names()`); `XN.icons.add(name, innerSvg)` for more |
| `XN.md.render/mount/strip/links`, `XN.hl.highlight(code, lang)`, `XN.viewers.*` | Markdown with `[[links]]`, code highlighter, media viewers (image, gif, video, audio, pdf, 3d, reader) |
| `XN.util.*` | `today()` (fixed demo day 2026-12-02), `esc`, `iso`, `addDays`, `diffDays`, `debounce`, `uid`, `slug`, `rng(seed)`, `groupBy`, `byId`, `copyText` ... |

### Search engine (`js/core/search/10-search.js`, DOM-free, tested by `tests/search.test.js`)

Per-field BM25-like score (title 3, alias 2.5, tags 2, subtitle 1.5, heading 1.5, body 1); accent and case folding;
typo tolerance (Damerau-Levenshtein behind a trigram index); French phonetic key; glued words ("sensorcalibration");
prefix completion (ghost text, Right arrow); AND with an OR fallback; facets per section and tag; `#tag` and `section:`
filters; "did you mean"; related items. A provider never indexes a secret (Vault: fields marked `secret` are skipped).

### `XN.net` (`demo/net.js`, DOM-free, tested by `tests/net.test.js`)

Shared contract of the OSINT lookups (Profiler) and the web search (Notebook, Profiler). No UI and no fake results: only the
catalogue, the policy and the helpers. Views call it at render time (never at load) and listen to `XN.bus` `"net"`.

| API | Use |
|---|---|
| `XN.net.catalogue`, `sources({use, seed, tab, enabled})`, `get(id)` | entries `{id, name, license, kind builtin/external, access offline/keyless/key/links, use [lookup/web/pwned], seeds, tab, host (plain text), rate, enabledDefault}`; external tools add `bin, installed, version, path` (fake detection) |
| `enabled(id)`, `setEnabled(id, on)` | on / off; a tool not found, or a keyed source without its key, is off |
| `route()`, `setRoute(r)`, `defaultRoute()`, `proxy(route?)` | `direct` / `tor` / `socks`; Tor is the default everywhere; proxy `{type, label, host, port}` or `null` |
| `allowed()`, `sensitiveOn()`, `setSensitiveOn(on)` | `{ok, reason}`; on a sensitive base lookups and web search are off (`reason: "sensitive-off"`) until enabled |
| `searxng()`, `setSearxng(url)`, `isPublicSearx()` | the user's instance (default `https://searx.example/`), public instances get a warning |
| `hasKey(id)`, `keyMask(id)`, `setKey(id, value)`, `clearKey(id)` | only a masked marker is kept |
| `log(kind?)`, `addRun({kind, seedType, seed, tools, route, findings})` | run log, newest first, 3 fake past runs; date = `XN.util.today()` |
| `defaultRoute()` (always `tor`), `guard(to)`, `setRoute(r, {defer})`, `appliedRoute()`, `pending()`, `apply()` | the guarded switch: direct warns, a sensitive / encrypted base also confirms; a deferred change waits for the "Validate / Reload" button |
| `scriptsOn()`, `setScriptsOn(on, {defer})`, `appliedScripts()` | scripts in viewed pages (reader, web page view), off by default; same deferral. UI helpers: `XN.app.netRouteSeg / netExtras / netBadges / netJsBadge / netBlocked` (`16-sources.js`) |
| `clearLog()`, `reset()` | empty the run log (settings, after a confirm); every net setting back to its default (the demo "Restore") |
| `fingerprint(text)`, `argv(toolId, seed)`, `legalSeen()`, `setLegalSeen()` | fake 64-hex SHA-256, argument array of an external tool (no shell), first-use notice |

State keys in `XN.state` (in memory is fine): `netRoute`, `netSensitiveOn`, `netSearxng`, `netEnabled`, `netKeys`, `netRuns`, `netLegal`.

### Level, sensitive and encrypted

`XN.state.get("level")` is `open | restricted | custom`; `XN.state.flags()` gives `{encrypted, sensitive}`. Notebook is open
only, Vault is restricted or custom, Profiler may be all three. Views read the flags and must degrade (no preview load, no
history, masked values) when `sensitive` is set; the POC only simulates this.

## Shared APIs (round 3)

All in `js/core/`, styles of these widgets in `css/shared.css`. Use them instead of a view-local version.

### Search (`10a-match.js`, `10b-search-ui.js`, c2dmp in `09a-c2dmp.js`)
- `XN.search.match(query, text)` -> `{score, tier, ranges}` or null. Tiers: exact > prefix > word > substring > c2dmp fuzzy; words are ANDed.
- `XN.search.rank(items, query, {fields: ["k" | {key, weight, get(item)}], threshold, limit, keepOrder})` -> `[{item, score, tier, field, ranges, index}]`; `XN.search.filter(...)` -> items. Never filter with `indexOf`.
- `XN.search.ranges / markNodes / markHtml / similarity / normalize / THRESHOLD`.
- `XN.ui.searchField({..., items, source, onPick(item), complete: false})`: completion popup (Up / Down, Ctrl+N / P, Tab / Enter, Esc). `XN.ui.completion(input, opts)` puts it on any input.
- `XN.ui.list(items, {filter | query})`, `XN.ui.table({..., filter | query, searchFields})`: `filter` filters and highlights, `query` only highlights.

### Palette and "/" (`11-palette.js`)
- `XN.palette.open(initial), close(), isOpen()`, `search(query, mode)`, `scopeOf`, `returnFocus`.
- `addSource(fn)` -> `[{id, section, title, meta, icon, route | run, tags, keywords}]`; `addAction(mode, fn(query, scope))`; `addPrefix(list, enabled)`.
- `claimSlash(viewId, fn)`: the view takes "/" (return false to open the palette). Ctrl+K always opens it. Deep link `?palette=<query>`.

### Top-bar slot (`12-shell.js`)
- `XN.shell.setTopbarSlot(node | null)`, `XN.shell.topbarSlot()`: the control of the current view; emptied when the view changes.
- `XN.shell.readOnly()`: true on a base opened read-only (`XN.app.session.readOnly`). The shell marks it and refuses the buttons with a `plus`, `edit` or `trash` icon; a view checks it for its other edit paths (drag, shortcuts, inline fields).

### Keyboard (`10c-keyboard.js`)
- Automatic: roving focus in `.menu`, tabs, `.seg`, `ul.list`, `table.dt`, side navigations; menu and dialog focus; skip link; focus kept across redraws.
- `XN.ui.roving(container, {items, axis: "v" | "h" | "both", typeahead, page, wrap})`, `XN.ui.keepFocus(fn)`; attributes `data-label` (type-ahead), `data-focus-key`.

### Archive export (`06c-archive.js`)
- `XN.ui.archiveExport({title, lead, fileName, formats, dataFormat, containers, format, level, items, sensitive, confirm(result, proceed), onDone(result), onClose})` -> `{el, close(), result()}`.
- `formats: [{id, label, ext, detail, warn, real, encrypted}]` = data formats. `dataFormat` = the format the user already chose: the dialog is locked to it (one read-only "Format:" line). Without it (several formats) the dialog offers the list. `warn`: shown while chosen. `real: true`: the plain file is written, else tagged "Simulated". `encrypted: true`: the format protects itself. A list of strings is the container list (older callers).
- `containers: ["zip", "7z", "tar.gz", "tar.zst", "file"]` (default: all), `format` = the initial one. `"file"` = plain file, no archive: the single checked item, under the extension of its `path`; offered only while at most one item is checked (chosen before, it gives way to zip with a note).
- `items`: array or `(dataFormatId) => array` of `{id, label, detail, size, checked, required, clear, path, data}`; `data` = string | bytes | `(dataFormatId) => either`.
- Written for real only without password: a .zip, or a plain file of a `real` data format (MIME from the extension).
- `result`: `{name, fileName, dataFormat, container, format, fallback, level, encrypted, cipher, readable, items, count, size, outSize, sha256, date, downloadable}`.
- `XN.archive`: `FORMATS` (archives only), `PLAIN`, `format, estimate, outName(name, container, encrypted, ext), extOf, mime, bytes, crc32, zip, strength`.

### Scroll (`11a-scroll.js`)
- Automatic on redraw, reload and Back. `XN.scroll.around(viewId, draw)`, `XN.scroll.keep(selector, fn)`, `XN.scroll.snapshot()`; attributes `data-scroll-key` (inner scroll box), `data-scroll-top` (links that start at the top).

### Link (`11b-link.js`; simulated in the demo only)
- `XN.ui.link(url, {label, title, tag: false, quietOk, onReplace(archiveUrl)})`: no `href`, status tag (ok, redirect, slow, gone, dead, archived), preview card on hover / focus (Tab or ArrowDown enter it).
- On a real server (`views/app/net/00-live.js`) an address is `unknown` until "Check now" (`XN.links.recheck(url)`); web search, lookups and network settings use the routes of [api/M9.md](api/M9.md).
- `XN.links.check(url)`, `XN.links.best(url)` (archive address for a dead link with a snapshot), `XN.links.fixture(url, {state, snapshot, title, finalUrl, ms})`.

### Content languages (`11c-content.js`)
- Value: `{en, fr, ...}`, or `{universal: x}`, or anything else (universal). State: `content.defaultLang`, `content.langs`, `content.fallback`, `content.untranslatedTags`.
- `XN.content.pick(value, lang?)` -> `{value, lang, wanted, translated, universal}`; `XN.content.text(value, lang?)` -> the value only.
- `XN.content.set(value, lang, text)`, `universal(value, on)`, `status(value)`, `isMulti`, `isUniversalKind(type)`, `defaultLang()`, `langs()`, `name(id)`, `LANGS`.
- `XN.ui.content(value, {lang, class})`, `XN.ui.langTag(pick)`, `XN.ui.langEditor({value, label, multiline, rows, universal, onChange})` -> node with `.value()`, `.input`, `.lang()`.
- Demo: palette "Content languages and author", or `?demo=content`.

### API client and store (`11e-api.js`, `11f-store.js`, `demo/fake-api.js`)
The data of the Notebook comes from the server; the other modes still read their demo data.
- `XN.api.request(method, path, {body, rev, query})` (and `get`, `post`, `put`, `patch`, `del`) calls `/api/v1` and gives the
  envelope `{status, data, rev, next}`. A refused call rejects with an `XN.api.Error` (`status`, `code`, `message`, `info`;
  `status` 0 and `net.unreachable` when the server does not answer). `rev` becomes `If-Match`. In server mode `XN.remote`
  (`core/data/11k-e2e.js`) seals what `fetch` carries and takes over the upload and the events. `XN.api.use(transport)` picks who talks: `XN.api.fetchTransport()` (the real
  server: `fetch` with the window cookie, `EventSource` on `/events`) or the fake backend.
- `XN.store` keeps one array per kind in the data set `XN.data.get(mode)` and sends what the views change. The views edit the
  records in place and call `XN.bus.emit("data", {mode})` (`nb.touch()`); the store compares each record with the last state the
  server confirmed and sends a `POST` (new id), a `PUT` with `If-Match` (changed) or a `DELETE` (gone), one request at a time, in
  order. A refused change is undone (the same record object is restored, a failed create is removed, a failed delete comes back)
  and `XN.bus` emits `store-error {mode, kind, id, op, code, message, conflict}` (a toast tells the user). After a 409 the record
  takes the server's version. `XN.store.save(kind, record)` and `remove(kind, id)` do the same with a promise.
- `XN.store.load(mode)` fetches every kind once; the shell waits for it before a render (`shell.whenLoaded`: a loading line, or the
  error with a Retry button). `XN.store.ready(mode)` is true for the modes that do not use the API. The changes made elsewhere
  arrive on `/events` (`change {base, kind, id, op, rev, author}`): the record is fetched again and replaced in place, unless the
  user edited it meanwhile (the next send then answers with the conflict). `lock`, `wipe` and `job` events go out on
  `XN.bus` as `api-event`.
- The contract (routes, wire shapes, error codes, kinds, limits, events) is ARCHITECTURE section 6; `XN.api`, `XN.store` and
  `demo/fake-api.js` follow it and nothing else is written here. What the web adds: the data set list of the `calendar` kind is
  `events` (`XN.store.SET_KEY`), the journal is keyed by its `date`, and the web relies only on the HTTP status and on
  `storage.conflict` (409).
- `demo/fake-api.js` is the server in memory (`XN.fakeApi.create(sets)`: the routes, codes and limits of section 6, `If-Match`, merge patch, events with
  heartbeat and 3 streams at most, `failNext`, `external`). A page that is not served over http(s), or `?api=fake`, uses it and adopts the demo data at once
  (`XN.store.attach`), so the screens read their data synchronously as before and every edit still goes through the same
  requests. `?api=real` forces the server. The node tests boot the same way (`tests/api.test.js`, `tests/store.test.js`).
- Derived, not served: the lists `people` and `sections` (authors, folders of the pages).
- The app views (TTY, formats, Bases) read `XN.store.data(mode)`: the loaded data set, or an empty one while the base is not
  loaded. The router loads every API mode that has an open base (`XN.store.loadAll`) before an app screen; a mode without an
  open base is skipped.

### Bases, unlock, lock, panic, heartbeat (`js/views/app/18..22`, `heartbeat-worker.js`)
The M2 screens of the real bases; the contract is ARCHITECTURE section 6, "Bases, levels, lock and wipe". They use `XN.api` (the fake
backend answers the same routes). Views: `app.bases` (`#/app/bases`, the picker) and `app.newbase` (`#/app/newbase`, the create form).
- `XN.bases` (`19-bases-model.js`): `list`, `create`, `unlock`, `lock`, the rules by mode (`rules`, `flags`, `validate`) and `message(err)`.
  A passphrase is read once from its field by `secretFrom(input)` (UTF-8 bytes in a `Uint8Array`, the field is emptied), sent as base64,
  and the array is zeroed in every case, success or failure. Strings: `18-bases-strings.js` (one table, EN and FR together).
- Picker: a row per base (`displayName ?? alias`, mode tag, level marks, locked / open here / read-only); Open bases open at once,
  locked ones open the unlock dialog (`XN.bases.unlockDialog`: password field, read-only box, remaining attempts, destroyed, busy).
  A base with `refused: true` shows the warning and no button.
- Create form: presets as radio chips, disabled by the mode (Notebook Open only, Vault never Open, the main role Open only); the
  display name needs its acknowledgement; both passphrase fields are read and emptied at each submit, a failed check asks them again.
- `XN.guard` (`20-guard.js`): `activate(base)` starts the guard of a base above level 0: the guard bar (name, sensitive and read-only
  marks, Lock, the panic hint), the event stream with its 35 s watch, and for a sensitive base the heartbeat and `XN.noStorage`.
  `lock()`, `panic()` (`Esc` x3 within 1.2 s, key auto-repeat ignored), `onEvent` (`lock` of this base, `wipe`), `lost(why)`.
  `dropState(reason)` zeroes the registered secrets (`secret`, `forget`, `zeroAll`), forgets the store and the data sets, closes the
  overlays and clears `#app`; the page then reloads on the picker (`lock`), goes to `/neutral` (`wipe`, `panic`) or stays on the lost screen
  (`lost`: no button, nothing reconnects). `XN.guard.nav` and `clock` are replaced by the tests.
- Heartbeat: `heartbeat-worker.js` (a same-origin file, CSP `script-src 'self'`) beats `POST /heartbeat` every 5 s and reports `beat` /
  `lost` (2 failures in a row); a hidden tab does not throttle a worker. Without a Worker (`file://`) the same code runs on the timers
  of the page (`window.XNHeartbeat`, loaded as a plain script).
- No browser storage on a sensitive base: `XN.noStorage` stops the writes of `02-state.js`, `11-palette.js` and `11a-scroll.js`; no file
  uses IndexedDB, the Cache API or a service worker (`tests/bases.test.js` scans for it).
- The window of a real server starts on the picker when no base is open (`XN.guard.boot`, called by `14-app.js`); the fake page keeps
  the POC landing (`?bases=1` starts it on the picker too, `?view=app/bases` opens it).

### Install, roles and settings (`js/views/app/23..27`)
The M3 screens; the contract is ARCHITECTURE section 6, "Install, roles and settings (M3 contract)". On a real server (or the fake backend
with `?bases=1`, `XN.install.real()`) they replace the simulated POC screens `#/app/install` and `#/app/settings`; the plain demo keeps
the POC ones. Strings: `23-install-strings.js` (`inst.*`, one table, EN and FR together).
- Roles: `GET /session` gives `appRole` (`main`, `launcher`, `serve`; `role` stays `owner`). `XN.install.loadSession()` reads it once
  (through `XN.bases.loadRole`, which now sets `bases.role = "main"` for the main app); `homeView()` is the first screen of the role:
  `app.start` for `main` (the home with the wizard and the discovery), `app.bases` (the picker) for the others. `#/app` (`app.home`) and
  `XN.guard.boot` (no base open) both follow it. The demo picks a role with `?approle=main|launcher|serve`.
- `XN.install` (`23-install-model.js`): the calls (`info`, `targets`, `check`, `run`, `job`, `launch`, `watch`, `scan`, `settings.get / put`)
  and the pure rules (`fit`, `steps`, `problem`, `body`, `validate`, `message`). Passphrases live in a `Uint8Array` (`form.pass`,
  `form.duress`), registered in `XN.guard`, zeroed by `run` whatever the answer, and by `dropSecrets` when the form becomes Open.
- Wizard (`24-install-wizard.js`, view `app.setup`, `#/app/setup/<step>`, `progress`): target (folders and removable drives of
  `GET /install/targets`, or a typed absolute path; the server checks it before the step ends with a stand-in name), system (an OS whose
  payload is missing is disabled), mode, level (the rules of the mode: notebook Open only, vault encrypted, profiler free), name (real
  name, alias or theme, display name with the clear-text warning and its acknowledgement), passphrase twice, duress, failures
  (0 to 50), summary (a second `check`, its warnings, the "replace the programs" switch when they are already there). An Open base skips
  passphrase, duress and failures. The passphrase fields become bytes when the step is left and are emptied; leaving the wizard (another
  view) or a failed job zeroes them and a sealed base is sent back to the passphrase step. Progress comes from the `job` events of the
  stream with a 1.5 s poll behind them (`XN.install.watch`); done shows the result and "Start the new copy" (`POST /jobs/{j}/launch`).
  A finished install starts over empty on the next visit.
- Home of the main app (`25-install-home.js`, view `app.start`): the wizard entry, the facts of `GET /install`, the discovery
  (`POST /bases/scan` on the usual places or one typed folder): Open bases open (read-only too), a refused one shows its warning and no button.
- Settings (`26-base-settings.js`, `XN.install.settingsView`, `#/app/settings/<baseId>`): alias, display name (acknowledgement) and
  maxFailures through `GET / PUT /bases/{b}/settings`, only the changed fields are sent; mode, level and name are read-only. While
  `editable` is false (`main_role`, `base_locked`, `not_sealed`, `read_only`) the fields are disabled and the reason is shown, with the
  usual unlock prompt for a locked base. Appearance (theme, language) stays on the page.
- Native window (`27-window.js`): `XN.install.windowed` / `backend` come from the session (`window` or `backend` member, else a window
  without location and menu bar); the root gets `data-xn-window` and `[data-browser-only]` controls are hidden by `css/guard.css`; a link
  with a target is refused (no tab); `XN.windowTitle` gives `document.title`: the listed name of the open base (alias or display name,
  never the real name) + `xnote`, else `xnote`.
- Fake backend (`demo/fake-api.js`): `install`, `install/targets`, `install/check`, `install` (job), `jobs/{j}`, `jobs/{j}/launch`,
  `bases/scan`, `bases/{b}/settings`, the `job` events; `server.autoJobs` (false in the tests: `server.stepJob()` runs one stage),
  `server.failJob`, `server.addFound`, `server.appRole`, `server.windowKind`, `server.binaries`, `server.launched`.
  Tests: `tests/install.test.js`; real browser check: headless Firefox over WebDriver BiDi on the demo.

### M4: the Notebook on the real routes (`09b-media.js`, `11g..11i`, `00f`, `00g`, `demo/fake-api-m4.js`)
The contracts are `docs/dev/api/M4-4A.md` (kinds), `M4-4B.md` (blobs), `M4-4C.md` (tables), `M4-4D.md` (graph, history, purge); `demo/fake-api-m4.js`
follows them (same codes, limits and shapes), so the demo and the node tests run every view. What the web does:

| Part | File | Rule |
|---|---|---|
| Binary upload | `11e-api.js` | `XN.api.upload(path, file, {onProgress, signal})`: the raw bytes of the `File` (no multipart, no JSON), `Content-Type` of the file, progress through `XMLHttpRequest`; the same error mapping. `XN.api.url(path)` gives a route URL. `table` joins the SSE event names |
| Media | `09b-media.js`, `08-media.js` | `XN.media`: upload, then the `media` record (type from the answer, size from `blobs/{id}/info`, never stored); viewers and players point at `/api/v1/b/{b}/blobs/{id}` (`Range` by the browser), never a `blob:` URL; every element made is dropped at lock / wipe (`XN.media.release`); the POC type `3d` is `model`. A media without a blob (demo) keeps its drawn placeholder. PDF.js / three.js plug in through `XN.media.renderers.pdf / model` |
| Decoy notice | `08-media.js` | on a base whose listing says `duress` is not `none`, the first import of the session says the decoy sees that other files exist and their sizes, not their content |
| Content languages | `11g-content-sync.js` | `GET/PUT /b/{b}/settings/content` fill and follow the `content.*` and `author.default` preferences; a stale revision takes the base's version; `known` feeds the author completion |
| Templates | `00g-use-template.js` | `POST /templates/{id}/use` writes the page or the journal entry (variables on the server); a journal day that exists asks, then appends with `If-Match` |
| Tables | `00f-table-rows.js`, `11-tables.js`, `11b` | rows are records (`rows`, id `<table>.<row>`), never a member of the table. The page asks `GET /tables/{t}/rows` (filters, sorts, `q`, group, `sum` of the footer; 100 rows, "load more" by cursor); a cell edit is one `PATCH` of the row (merge patch, `If-Match` of the row); a new / deleted row is a `POST` / `DELETE`; a column type change asks a dry run, then one bulk write; the table the server answers replaces ours (`XN.store.adopt`); the `table` event drops the row cache |
| Graph | `03-graph.js` | `GET /b/{b}/graph` is mapped to the model of the shared renderer (`nb.graphFromServer`); refetched after a `data` event; the POC model draws until the answer comes |
| History | `11h-history.js`, `11i-history-ui.js` | drawer of the versions of a record (wiki "More", snippets, journal), the line diff against the current version, the revert with the current `If-Match`; the trash and the purge panels sit in the base settings of a real server (`POST /purge/plan`, then `POST /purge`, the `job` events, `GET /purge` finds a running one) |

Row search of the tables, the table export and the wiki backlinks of table relations are not in the data set any more (the rows are the server's): M5 (search) and M8 (export) own them.

### Author (`11d-author.js`)
- State: `author.default` ("Anonymous"). `XN.author.get(), set, known, remember, addSource(fn), stamp(name?)` -> `{author, date}`.
- `XN.ui.authorField({value, label, help, names, onChange})` -> node with `.input`, `.value()`: in every edit form.
- `XN.ui.editedBy({author, date} | name, date?)`: in histories.

## CSS rules (Graphite only)

- The POC has ONE look, `Graphite` (the xdesk Qt theme: 40 px head strips, 32 px controls, 3 px accent bar on the active row). There is no
  style switch, no `data-style` and no `[data-style=...]` rule; `<html>` only carries `data-theme` = light | dark and `lang` = en | fr.
  The other styles (console, cluster, ops) and the 5 TTY styles live ONLY in `styles.html` / `styles/` (link "Styles" in the POC bar).
- Components only use tokens (`tokens.css`): colors (`--bg --surface --surface-head --text --muted --border --accent --accent-soft --warn --ok
  --danger --code-bg`, never a raw color) and metrics (`--fs --fs-s --fs-xs --radius --gap --card-gap --ctl-h --head-h --status-h --topbar-h
  --sidebar-w --content-max`). Light tokens are darkened to WCAG AA (`tests/layout.test.js` checks the contrast of both themes).
- A mode CSS file (`css/<mode>.css`) uses tokens and the primitives of `layout.css` only, so it follows both themes for free.
- Responsive: usable from ~900 px (sidebar + content) down to a phone (sidebar becomes a drawer at <= 860 px, rail mode and split view stack,
  property rows stack at <= 600 px). `:focus-visible` ring everywhere, 44 px targets on `pointer: coarse`, no hover-only action
  (row actions are always visible on touch).
- No view CSS for a layout a primitive already gives (side on the right, borderless side, wrapping chips, stepper, secret rows, panel tones): use the option.
- Deep link: `index.html?theme=dark&lang=fr&view=notebook.wiki` (or a `#/mode/view/params` hash); `?tty=1` / `?tty=demo` open the TTY preview.

### Focus, selection and popovers

- ONE ring, set in `base.css`, drawn INSIDE the element (`outline-offset: -2px`) so no scroll box or card cuts it. A view CSS adds no
  focus rule of its own, and never an outer outline or shadow on focus (checkboxes, radios, ranges and plain links are already handled).
- A `:focus*` or selected rule (`.on .sel .active .now`, `aria-selected / current / pressed / checked`) changes colors, background or
  inset shadow only: never border width, padding, margin, size or font weight. `tests/layout.test.js` scans every CSS file for both rules.
- Keyboard navigation: the focused `.row`, `tr`, menu item and `[role=option|row|treeitem|menuitem]` are tinted and ringed by
  themselves. When the focus stays on a container (aria-activedescendant, completion popup), mark the active row with `.kb-active`
  (or `data-active="true"`).
- Skip link: `a.skip-link`, first child of `body`; hidden until focused.
- A popover is a child of `body` (never inside the card it belongs to), placed with `ui.placeMenu(el, anchor)`; `ui.menu` does it.
  `el` must be `position: absolute`; give it `overflow-y: auto`.
- A scroll container with a sticky head needs `scroll-padding` so the focused row is not hidden under it.
- Nothing overlaps. The top bar keeps `--bar-line` free at its bottom (the accent line of a sensitive base), so a control is 44 px high
  at most there, `--ctl-h` with a mouse; below 861 px the slot control keeps its size and the breadcrumb gives way. A new top bar
  child is added to the guard of `tests/layout.test.js`. No negative margin or absolute box on the bar, a toolbar or a stepper.
- Stars: `XN.icon("star")` is outlined; it is filled gold (`--star`) inside `.on`, `[aria-pressed=true]`, a list row or `.is-gold`.

## Layout and ergonomics guide

Build every screen from these primitives (`js/core/ui/06a-ui-layout.js`, styles in `css/layout.css`); do not write a new card / toolbar / table.
The older helpers (`ui.card`, `ui.field(label, control)`, `ui.modal`, `ui.toast`...) keep working.

| Need | Primitive | Signature |
|---|---|---|
| A screen (title, lead, main action, tabs) | `ui.page` | `ui.page({title, lead, eyebrow, primary (spec or Node), secondary[], tabs:{options,value,onChange}, wide}, ...children)` |
| A framed block with a head strip | `ui.panel` | `ui.panel({title, icon, count, actions[], footer, flush, tone:"ok"\|"warn"\|"danger", class}, ...body)` |
| A group without a frame | `ui.section` | `ui.section(title, actions, ...children)` |
| Label / value pairs (with copy, secrets) | `ui.props`, `ui.propRow` | `ui.props([{k, v, copy: true\|string\|fn, mono, tone}])`; secret row `{k, secret: true, reveal: () => text, onHide, render(text, box), mask, block, copy}` (hold to reveal, `ui.hideSecrets()` hides all) |
| A button from a spec | `ui.action` | `ui.action({label, icon, onClick\|href, primary, danger, ghost, sm, pressed, title, disabled})` (`pressed` = a toggle, aria-pressed) |
| Copy a value | `ui.copyButton` | `ui.copyButton(text \| () => text, what, onCopy?)` |
| Search + filters + view switch + count | `ui.toolbar`, `ui.searchField` | `ui.toolbar({search, filters[], selects:[{label,options:[{value,label}],value,onChange}], seg, chips, view:{value,onChange}, count (text or Node), actions[]})` -> node with `setCount(textOrNode)` |
| List left, detail right | `ui.split` | `ui.split({side, main, empty, sideWidth, sidePosition:"right", sideBox:false})` |
| Side navigation with headings | `ui.nav` | `ui.nav({label, sections:[{title, items:[{label, icon, href\|onClick, badge, active}]}]})` |
| Dense list of items | `ui.list` | `ui.list([{id, title, sub, meta, icon, badge, selected, href, onClick, actions[]}], {dense, empty, query, onClear, actionsVisible:"always"})` |
| Data table | `ui.table` | `ui.table({cols:[{key,label,align:"num"\|"end",sortable,render,mono,width}], rows, sort, onSort, selected, onRow, rowId, rowClass(row), actions(row), actionsVisible:"always", groups:[{title,count,rows}], sortLocal, empty, query, onClear, caption})` (`ui.sortRows(rows, sort, cols)` sorts yourself) |
| Status / category marks | `ui.dot`, `ui.tag` | `ui.dot("ok"\|"warn"\|"danger"\|"accent", text)`, `ui.tag(text, kind)` |
| A number to watch | `ui.kpi` | `ui.kpi({label, value, sub, delta, tone, icon, href, onClick, spark})` |
| The home of a mode | `ui.dash` | `ui.dash({kpis[], quick[], recent, alerts, activity, extra})` |
| Empty / loading / error / empty search | `ui.state` | `ui.state({kind:"empty"\|"loading"\|"error"\|"noresults", title, text, icon, action, secondary, onRetry, query, onClear})` |
| Detail or form beside the list | `ui.drawer` | `ui.drawer({title, body, actions[], width, onClose})` -> `{close()}` |
| Form field with help and live validation | `ui.field` | `ui.field(label, control, {help, error, required})` -> the node is the handle: `.input`, `.setError(text\|"")`, `.setHelp(text)` (no rebuild, the focus stays while typing) |
| Steps of a wizard | `ui.stepper` | `ui.stepper([label \| {label, onClick, disabled, done}], at, {vertical, label})` |
| Confirm a destructive action | `ui.confirmDanger` | `ui.confirmDanger(title, text, onYes, label)` |

### Placement rules

- ONE primary button per screen, top right of the page header (`primary`); secondary actions next to it, never more than 3 visible (the rest in a menu).
- Filters and search sit in a toolbar ABOVE the list or table, never inside it; the result count sits at the end of the toolbar.
- Master / detail: the list on the left (`ui.split`), the detail on the right; on a phone they stack. A form that edits one item opens in a `ui.drawer`.
- Destructive actions (delete, wipe, revoke) are separated: a `danger` button at the END of a panel footer or in a `tone:"danger"` panel,
  never next to the primary one, and ALWAYS confirmed with `ui.confirmDanger` (the dialog names the object and the consequence).
- Nesting depth: page > panel > (table | props | list). No panel in a panel, no more than 2 levels of tabs.
- A search or a filter that leaves nothing: `ui.state({kind:"noresults", query, onClear})` (or `query` / `onClear` on `ui.list` / `ui.table`), never a bare "empty" state.
- A count that changes while the user types: `toolbar.setCount(...)`, never a querySelector. A toggle (favorite, pin): `pressed` on the action. Row actions that must always show (inline forms, fixes): `actionsVisible: "always"`.
- Rows to dim or mark: `rowClass` (`is-dim`, `is-mark`); rows of several groups in ONE table: `groups`.
- Every list or table has its three states: `ui.state` empty (with the action that fills it), loading, error (with retry).

### Density and text

- Text sizes: page title 20 px, panel head 11 px uppercase (letter-spaced), body 13 px (`--fs-s`), meta / labels 11-12 px (`--fs-xs`), KPI value 26 px.
- Rows are 40 px (32 px with `dense`), table cells 6x10 px, controls 32 px (44 px on touch). Numbers are right-aligned and tabular (`align: "num"`).
- Anything the user may paste elsewhere (id, hash, address, secret, path) gets a copy button (`copy: true` in `ui.props`, `ui.copyButton`).
  Secrets stay masked until revealed.
- Text is short: a button is a verb (2 words max), a title a noun, a help text one sentence. Color is never the only signal (dot + text, tag + text).

### A mode home (dashboard grid)

A mode home is `ui.dash` and always contains, in this order: a row of KPI tiles (3-5 numbers that link to the filtered list), the quick actions
(2-4 buttons: create / import / search / open the last item), then two columns: recent items (main) and alerts + activity (side).
Alerts have a tone and a target; an empty column shows a `ui.state` empty, never a blank area.

### Snippets

```js
const ui = XN.ui, t = XN.t;
return ui.page({ title: t("x.title"), lead: t("x.lead"), primary: { label: t("x.new"), icon: "plus", onClick: create } },
    ui.toolbar({ search: { value: q, onInput: setQ }, count: t("x.count", { n: rows.length }) }),
    ui.split({ side: ui.list(items, { dense: true }), main: ui.panel({ title: t("x.detail"), actions: [{ label: t("x.edit"), onClick: edit }] },
        ui.props([{ k: t("x.id"), v: id, copy: true, mono: true }])) }));
// table with sort and row actions
ui.table({ cols: [{ key: "n", label: t("x.name"), sortable: true }, { key: "size", label: t("x.size"), align: "num" }], rows, sort, onSort,
    actions: function (row) { return [{ label: t("x.open"), onClick: open }]; }, empty: { title: t("x.none") } });
// home, states, destructive action
ui.dash({ kpis: [{ label: t("x.k1"), value: 12, href: "#/m/list" }], quick: [{ label: t("x.new"), primary: true }], recent: panelNode, alerts: panelNode });
ui.state({ kind: "error", title: t("x.err"), onRetry: reload });
ui.confirmDanger(t("x.del"), t("x.del.text"), doDelete, t("x.del.go"));
```

### TTY (rounded canvas, `--tty`)

- Every `--tty` screen is a list of blocks (`tty.blocksOf(screen)` in `14-tty-model.js`, drawn by `15a-tty-blocks.js`, rendered on a canvas by `15-tty.js`): rounded boxes
  with the label in the border, tinted callouts, tables, bars (live wave / countdown), sparklines, images (half blocks), animation, 3D wire model, tree, key hints.
  A screen without `blocks` is converted from its text `body` lines, so the text frame (`tty.frame`) and its tests never change.
- `?tty=demo` (or key `d`) shows every kind of block. Animations stop off screen, in a hidden tab and with reduced motion. Without a canvas the text mirror is shown.

## Conventions

- English everywhere (code, comments, files); UI strings in EN and FR, none hard-coded in a view. `tests/check.test.js` fails on a
  missing key or a placeholder that differs between EN and FR.
- 4 spaces, double quotes, semicolons, `const` first, no ES module, no `eval`, no network; `try / catch` around localStorage.
- Fake data: invented and neutral only (example domains, 192.0.2.0/24 and 198.51.100.0/24, 555 numbers, the public test
  mnemonic and test card numbers). Document the shape at the top of the data file.
- A view redraws through `ctx.refresh()`; when a text field is typed in, redraw only the list below it (see `08-media.js`).
- No 3rd-party code. Nothing leaves the page. Edits are kept in memory (the POC resets on reload).

## Fake data

| File | Content |
|---|---|
| `demo/notebook.js` | "Harbour Notes": 23 pages (broken links and an orphan on purpose), 12 journal days, 15 tasks, events, 15 media, 10 bookmarks, 8 snippets, 6 templates, 3 tables |
| `demo/profiler.js` | "Case Blue Heron": 30 entities (person, org, place, account, email, phone, domain, ip; 29 in the file + 1 added by `js/views/profiler/lib/00-extra-data.js`), 41 relations (40 + 1), 40 timeline events, 14 sources (verified / probable / rumor), attribute history with author |
| `demo/vault.js` | "Personal Vault": 26 entries (accounts, TOTP, API keys, documents, SSH / GPG keys, recovery phrase, cards, Wi-Fi, secure notes); every secret is a placeholder |

## Status (phase 1)

Done: shell, switches, search / palette, Notebook complete, data of the 3 modes. To build: the Profiler screens
(`#/profiler/entity/<id>`, `timeline`, `sources`, graph), the Vault screens (`#/vault/entry/<id>`, generator, audit) and the
application screens (`#/app/*`: launch, settings, scenarios). Until then a mode without views shows a "coming" card.

## Styles page (`styles.html`)

- A standalone page (not part of `index.html`, so `tests/check.test.js` does not cover it; `tests/styles.test.js` does): `styles.html` + `styles/`
  (`strings.js`, `gui.js` the 4 GUI mini screens, `styles.css`, `page.js`, and the TTY engine `tty-core.js` cell grid + canvas, `tty-art.js`
  images / 3D / graphs, `tty-doc.js` palettes + Doc, `tty-styles.js` the 5 TTY styles, `tty-demo.js` the shared demo document).
- The TTY styles are a real monospace cell grid (100 columns) drawn on a canvas, links are clickable cells, animations run in one rAF loop,
  paused when off screen, hidden, or with `prefers-reduced-motion`.
- The "Components" tab (`#components`, `#components-<id>`) shows the shared widgets live: `components.js` draws one section per component with
  a frame per theme, and each frame is `components.html?c=<id>&theme=&lang=` (the real POC scripts and CSS, which would clash with
  `styles.css`; content in `frame.js`, its layout in `frame.css`). A new shared widget: add it to `XN.components.LIST` (`components.js`),
  to `D.IDS` and `BUILD` (`frame.js`), its `cmp.<id>.name` / `.desc` strings, its script or stylesheet in `components.html` when needed, and
  what the frame must show in `SHOWN` (`tests/styles.test.js`). Nothing in a frame may take the focus or call `scrollIntoView` at load.
