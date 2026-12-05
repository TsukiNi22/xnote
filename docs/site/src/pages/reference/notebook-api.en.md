+++
title = "Notebook API (M4)"
summary = "The routes, events and error codes added in v1.4.0: calendar, tasks, templates, backlinks, content settings, blobs, tables, graph, history, revert, trash and purge."
section = "reference"
order = 8
keywords = "api routes calendar tasks journal templates use backlinks settings content blobs upload range tables rows query columns type options graph history revert trash purge plan job events change table job errors codes"
+++

All routes are under `/api/v1/b/{b}` and follow the [conventions](page:api#conventions). They work the same on an Open and a sealed base; a read-only open answers 403 `storage.read_only` to every write; a locked sealed base answers 423 `api.base_locked`. The contracts are `docs/dev/api/M4-4A.md` to `M4-4D.md`.

## Routes {#routes}

| Route | Does |
|---|---|
| `GET /calendar?from=&to=&show=` | events overlapping the range, tasks due in it and journal days; 366 days at most; `from` and `to` together |
| `GET /tasks?state=&tag=&page=&from=&to=&today=&sort=` | filtered task list (states `open`, `overdue`, `today`, `week`, `later`, `someday`, `done`) |
| `GET /journal?from=&to=&tag=&mood=&order=` | filtered journal list |
| `POST /templates/{id}/use` | makes a page or a journal entry; body `{author, into?, title?, date?, time?, lang?, id?, data?, dryRun?}` |
| `GET /{kind}/{id}/backlinks` | `[{kind, id, edge, title, date}]`, 2000 at most |
| `GET`, `PUT /settings/content` | content languages and default author; `PUT` needs `If-Match` (0 before the first write) |
| `POST /blobs` | upload a file: raw body, `Content-Length` required, 4 GiB at most; 201, or 200 with `reused: true` |
| `GET /blobs/{id}` | the bytes, with `Range`, `If-Range`, 206, 416; `?download=1` for an attachment |
| `GET /blobs/{id}/info`, `GET /blobs/usage`, `DELETE /blobs/{id}` | `{id, size, mime, type, created}`, `{count, bytes, duress}`, delete (refused while a record uses it) |
| `GET /tables/{t}/rows?view=&filter=&sort=&q=&group=&key=&sum=&cols=&lang=&today=&limit=&cursor=` | the rows of a table, filtered, sorted, grouped, summed |
| `POST /tables/{t}/columns/{c}/type` | converts a column; `dryRun` counts the values lost |
| `DELETE /tables/{t}/columns/{c}`, `POST /tables/{t}/columns/{c}/options` | delete a column, rename a choice; each needs `If-Match` of the table |
| `GET /graph?view=&categories=&open=&around=&depth=&limit=` | nodes, edges and categories of the base |
| `GET /{kind}/{id}/history`, `GET /{kind}/{id}/history/{rev}` | revisions newest first, one revision with its snapshot |
| `POST /{kind}/{id}/revert` | `{author, rev?}` with `If-Match`: a new revision of an old one, or a restore of a deleted record |
| `GET /trash?kind=` | deleted records, newest deletion first |
| `POST /purge/plan`, `POST /purge`, `GET /purge` | what a purge would remove, start it (202, a job), the last purge job |

`graph`, `trash`, `purge` and `settings` are routes of a base, no longer record kinds (400 `storage.invalid_kind`). Lists of a kind keep the cursor shape; a filtered list adds `total`.

## Events {#events}

| Event | When |
|---|---|
| `change {base, kind, id, op, rev, author}` | any record written; `op` is `create`, `update`, `delete` or `revert` (a restore is a revert); a template use sends the one of the record it made |
| `table {base, table, op, rows, rev, author}` | a column route (`type`, `delete_column`, `options`) ran; no `change` per row is sent for it |
| `job {id, kind: "purge", base, state, progress, stage}` | each step of a purge; the last one is `done` or `failed` |

The graph has no event: the page reads it again after `change`.

## New error codes {#errors}

| Status | Code | When |
|---|---|---|
| 400 | `notebook.table_cell` | a cell refused by its column type |
| 400 | `notebook.table_column` | unknown column, the title column changed, a table write that drops or retypes a column, a view naming a column it cannot use |
| 400 | `notebook.table_query` | a filter, sort, group, key, sum, cols, lang, today or cursor of a row query refused |
| 404 | `notebook.table_missing` | a row written for a table that does not exist or is deleted |
| 400 | `graph.invalid_query` | a graph parameter refused (view, category, depth, limit, open) |
| 404 | `graph.node_not_found`, `graph.unsupported` | `around` names no node; the base mode (Vault) has no graph |
| 404 | `storage.revision_not_found` | the revision was purged or never written |
| 409 | `storage.purge_busy` | a purge of this base is running |
| 404 | `storage.blob_not_found` | unknown or invalid file id |
| 409 | `storage.blob_in_use` | delete of a file a live record uses |
| 413 | `storage.blob_too_large` | over 4 GiB, or more bytes than announced |
| 415 | `storage.blob_mime` | type refused, or content that does not match the declared type |
| 416 | `storage.blob_range` | `Range` outside the size |
| 429 | `storage.blob_busy` | two uploads already run on this base |
| 507 | `storage.no_space` | the free space of the base folder is under `Content-Length` |
| 500 | `storage.blob_damaged` | a size or a tag does not match (no detail) |
| 503 | `storage.base_closed` | the base was locked or wiped during the request |

Also used: `notebook.invalid` and `notebook.limit` (a record refused), `notebook.unknown_kind`, `api.precondition_required` (428, a write without `If-Match`), `storage.conflict` (409, `info.rev` is the current one) and `api.timeout` (504, the base worker took over 15 s). A 5xx never carries a detail.

## Files over the API {#blobs}

An upload is the raw file as the body with its `Content-Type`; no form and no JSON. A file opened directly gets `Content-Security-Policy: default-src 'none'; sandbox`. Above level 0 the answer is `Cache-Control: no-store` with no validator; on a level 0 Open base it has a strong `ETag` and answers 304. The file format is in [Blob format](page:blob-format#layout).
