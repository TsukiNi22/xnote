# xnote - web front-end

Interactive proof of concept of xnote: three modes (Profiler, Notebook, Vault), one visual style (Graphite), two themes, two
languages and a search that really works on fake data. Nothing is stored or sent: no server, no network, no real secret.

## Open it

Double-click `web/index.html` or open it in a browser (`file://`). Chromium and Firefox are enough; no build, no install.

Deep link for demos (overrides the saved choices for that load):

```text
index.html?theme=dark&lang=fr&view=notebook.wiki&level=open
```

## The POC toolbar (bottom, always visible)

| Switch | What it does |
|---|---|
| Styles page | the POC is Graphite only (the xdesk Qt look); the other 3 GUI styles and 5 TTY styles are compared in `styles.html` (link "Styles" in the POC bar) |
| Theme | light / dark (sun / moon), follows the system the first time |
| Language | EN / FR: every visible string and the data titles that have both languages |
| Mode | Profiler / Notebook / Vault: another sidebar, another fake base, another search index |
| Level | Open / Restricted / Custom badge; Custom shows the encrypted / sensitive checkboxes. Sensitive disables previews and traces (simulated) |
| `POC` pill | collapses the toolbar |

The choices are saved in the browser (`localStorage`), except when a deep link is used.

## Search

`Ctrl+K` or `/` anywhere. Try: `sensor calibraton` (typo), `calib` -> ghost completion (Right arrow accepts), `sensorcalibration` (glued words),
`#hardware` (tag filter), `section:tasks`, `levin` -> "levain" and accents (French sounds), `Tab` to change facet,
arrows to move, `Enter` to open, `Esc` to close. Results are grouped by section with counts; the right pane previews the hit.

## What works and what is simulated

| Works (real) | Simulated |
|---|---|
| Notebook: Markdown wiki, `[[links]]`, backlinks, draggable graph, templates, journal, tasks, calendar, media viewers, bookmarks reader, snippets, tables (typed columns, filters, sorts, table / cards / kanban) | Persistence (edits live in memory until reload), file import, real media files (drawn placeholders), page fetching and archiving of bookmarks, encryption and sensitive mode |
| Search engine on the current base, i18n, Graphite x 2 themes, router, keyboard navigation | Profiler and Vault screens (data and search are ready, screens come in the next sessions: "coming" card) |

## Checks

```bash
node --test --test-concurrency=1 "web/tests/**/*.test.js"   # every test (Node 22: a quoted glob, not the directory)
node web/tests/core/check.test.js                              # syntax, EN = FR strings, index.html references
node web/tests/core/csp.test.js                                # no inline script / style / handler (CSP of the server)
```

See `docs/dev/UI.md` to add a view, or a mode.
