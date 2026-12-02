# xnote - POC

Interactive proof of concept of xnote: three modes (Profiler, Notebook, Vault), three visual styles, two themes, two
languages and a search that really works on fake data. Nothing is stored or sent: no server, no network, no real secret.

## Open it

Double-click `poc/index.html` or open it in a browser (`file://`). Chromium and Firefox are enough; no build, no install.

Deep link for demos (overrides the saved choices for that load):

```text
index.html?style=ops&theme=dark&lang=fr&mode=notebook&level=open#/notebook/graph
```

## The POC toolbar (bottom, always visible)

| Switch | What it does |
|---|---|
| Style | `Graphite` (the Qt desktop look: full-height sidebar, cards), `Console` (terminal-first, mono, boxes), `Cluster` (the xcluster web look, orange accent), `Ops` (dense, panels, status bar) - all taken from the xsuite apps; compare them, with 5 TTY styles, in `styles.html` (link "Styles" in the POC bar) |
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
| Search engine on the current base, i18n, 3 styles x 2 themes, router, keyboard navigation | Profiler and Vault screens (data and search are ready, screens come in the next sessions: "coming" card) |

## Checks

```bash
node poc/tests/check.js        # syntax, EN = FR strings, index.html references
node poc/tests/search.test.js  # search engine
```

See `ARCHITECTURE.md` to add a view, a mode or a style.
