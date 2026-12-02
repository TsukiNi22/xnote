# xnote POC - architecture

Static, offline, no build: open `poc/index.html` (file://). No server, CDN, web font, ES module or network call.
Every script is a classic `<script>` IIFE with `"use strict"` sharing ONE global namespace, `XN`.

## File layout

```text
poc/
  index.html              script / link lists, one marked block per mode (the only shared file)
  css/                    tokens.css base.css components.css  style-{graphite,console,cluster,ops}.css  <mode>.css
  js/core/                00-ns .. 13-strings, 14-app (boot, always last) - do not edit without need
  js/data/<mode>.js       fake data + search provider of a mode
  js/views/<mode>/        00-model.js? 01-strings.js, 02-*.js ... one file per screen
  tests/                  search.test.js (engine), check.js (syntax, EN = FR strings, index.html)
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
A view must not keep its own copy of the language, style or theme: `refresh()` is called when they change.

## APIs

| API | Use |
|---|---|
| `XN.h("div.cls#id", attrs, ...kids)`, `XN.s(...)` | DOM / SVG builder (`onclick`, `class`, `style: {}`, `html`); arrays and null are fine as kids |
| `XN.bus.on/off/emit` | events: `pref`, `pref:<name>`, `route`, `data`, `pocbar`, `levelchange` |
| `XN.state.get/set/all/flags` | prefs (style, theme, lang, mode, level, custom) saved in localStorage `xnote-poc-prefs`; `flags()` -> `{encrypted, sensitive}` of the current level |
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

### Search engine (`js/core/10-search.js`, DOM-free, tested by `tests/search.test.js`)

Per-field BM25-like score (title 3, alias 2.5, tags 2, subtitle 1.5, heading 1.5, body 1); accent and case folding;
typo tolerance (Damerau-Levenshtein behind a trigram index); French phonetic key; glued words ("sensorcalibration");
prefix completion (ghost text, Right arrow); AND with an OR fallback; facets per section and tag; `#tag` and `section:`
filters; "did you mean"; related items. A provider never indexes a secret (Vault: fields marked `secret` are skipped).

### `XN.net` (`js/data/net.js`, DOM-free, tested by `tests/net.test.js`)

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

## CSS rules per style

- The 4 styles (`graphite` default, `console`, `cluster`, `ops`) are really different layouts, selected by `<html data-style>`
  (`data-theme` = light | dark, `lang` = en | fr; JS always sets all three).
- Components only use tokens: colors (`--bg --surface --text --muted --border --accent --accent-soft --warn --ok --code-bg
  --node --line`, never a raw color) and density tokens (`--fs --fs-s --fs-xs --radius --gap --pad --card-pad --ctl-h
  --topbar-h --sidebar-w --content-max --row-pad`). A style file overrides tokens and layout under `:root[data-style="..."]`.
- A mode CSS file (`css/<mode>.css`) uses the tokens only, so it follows all 4 styles and both themes for free. A rule that
  must differ per style goes under `:root[data-style="ops"] ...` in the same file.
- Tokens of a theme exist in 3 blocks (`:root`, the `prefers-color-scheme` fallback, `:root[data-theme="dark"]`).
- Responsive (480 / 600 / 860 / 1100 / 1340 px), `:focus-visible`, 44 px targets on `pointer: coarse`, no hover-only action.

## Conventions

- English everywhere (code, comments, files); UI strings in EN and FR, none hard-coded in a view. `tests/check.js` fails on a
  missing key or a placeholder that differs between EN and FR.
- 4 spaces, double quotes, semicolons, `const` first, no ES module, no `eval`, no network; `try / catch` around localStorage.
- Fake data: invented and neutral only (example domains, 192.0.2.0/24 and 198.51.100.0/24, 555 numbers, the public test
  mnemonic and test card numbers). Document the shape at the top of the data file.
- A view redraws through `ctx.refresh()`; when a text field is typed in, redraw only the list below it (see `08-media.js`).
- No 3rd-party code. Nothing leaves the page. Edits are kept in memory (the POC resets on reload).

## Fake data

| File | Content |
|---|---|
| `js/data/notebook.js` | "Harbour Notes": 23 pages (broken links and an orphan on purpose), 12 journal days, 15 tasks, events, 15 media, 10 bookmarks, 8 snippets, 6 templates, 3 tables |
| `js/data/profiler.js` | "Case Blue Heron": 30 entities (person, org, place, account, email, phone, domain, ip; 29 in the file + 1 added by `js/views/profiler/00-extra-data.js`), 41 relations (40 + 1), 40 timeline events, 14 sources (verified / probable / rumor), attribute history with author |
| `js/data/vault.js` | "Personal Vault": 26 entries (accounts, TOTP, API keys, documents, SSH / GPG keys, recovery phrase, cards, Wi-Fi, secure notes); every secret is a placeholder |

## Status (phase 1)

Done: shell, switches, search / palette, Notebook complete, data of the 3 modes. To build: the Profiler screens
(`#/profiler/entity/<id>`, `timeline`, `sources`, graph), the Vault screens (`#/vault/entry/<id>`, generator, audit) and the
application screens (`#/app/*`: launch, settings, scenarios). Until then a mode without views shows a "coming" card.

## Styles page (`styles.html`)

- A standalone page (not part of `index.html`, so `tests/check.js` does not cover it; `tests/styles.test.js` does): `styles.html` + `styles/`
  (`strings.js`, `gui.js` the 4 GUI mini screens, `styles.css`, `page.js`, and the TTY engine `tty-core.js` cell grid + canvas, `tty-art.js`
  images / 3D / graphs, `tty-doc.js` palettes + Doc, `tty-styles.js` the 5 TTY styles, `tty-demo.js` the shared demo document).
- The TTY styles are a real monospace cell grid (100 columns) drawn on a canvas, links are clickable cells, animations run in one rAF loop,
  paused when off screen, hidden, or with `prefers-reduced-motion`.
