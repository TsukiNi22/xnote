+++
title = "JSON API"
summary = "Summary of the /api/v1 conventions, record routes, errors and events; the full contract is ARCHITECTURE section 6."
section = "reference"
order = 2
keywords = "api json rest records routes if-match revision patch cursor limit fields errors status codes events sse conflict 409"
+++

Full contract: [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 6. This version serves the routes below; the install, jobs, scan and settings routes are in [Install API](page:install-api#routes); the calendar, tasks, templates, files, tables, graph, history and purge routes are in [Notebook API](page:notebook-api#routes).

## Conventions {#conventions}

- Success: `{"data": ..., "rev": <n>}`. Error: the HTTP status and `{"error": {"code": "storage.conflict", "message": "...", "info": null}}`.
- A record is `{id, rev, created, updated, data}`; `created` and `updated` are ISO 8601 UTC text.
- Writes carry `author` (display name, 128 bytes at most): `{author, id?, data}` on `POST`, `{author, data}` on `PUT` and `PATCH`, `?author=` on `DELETE`.
- `PUT`, `PATCH` and `DELETE` need `If-Match: <rev>` (the revision read, bare or quoted).
- `PATCH` is a JSON merge patch (RFC 7386) of `data`; `PUT` replaces it.
- Lists: `?limit=` (1 to 1000, 100 by default), `?cursor=` (the `next` of the previous page), `?fields=` (only these members of `data`).

## Routes {#routes}

| Route | Does |
|---|---|
| `GET /api/v1/session` | role, `appRole` (`main`, `launcher`, `serve`), version, language, flags of the open base, `launchBase` (id of the locked base given on the command line, else `null`) |
| `GET`, `POST /api/v1/b/{b}/{kind}` | list with cursor, create with an optional client id |
| `GET`, `PUT`, `PATCH`, `DELETE /api/v1/b/{b}/{kind}/{id}` | read, replace, merge patch, delete |
| `GET /api/v1/bases` | every base found, with its level and state (never opens one) |
| `POST /api/v1/bases` | creates a base, already unlocked (201) |
| `POST /api/v1/bases/{b}/unlock` | unlocks a sealed base (`passphrase` base64, optional `readOnly`) |
| `POST /api/v1/bases/{b}/open` | opens an Open base (no passphrase), optional `readOnly` |
| `POST /api/v1/bases/{b}/lock` | saves, zeroes and locks it |
| `POST /api/v1/panic` | wipes everything sensitive, then 401 until the next launch |
| `POST /api/v1/heartbeat` | the page heartbeat of a sensitive base (`{ttl: 20}`) |
| `GET /neutral` | a blank page without cookie, `Clear-Site-Data` |
| `GET /api/v1/b/{b}/search` | full-text search: `q`, `kinds`, `lang`, `limit`, `group=kind`, cursor pages; `index: {state, pending, progress}` ([Search](page:search)) |
| `GET /api/v1/b/{b}/search/status`, `POST .../search/rebuild` | state of the index (`building` while it fills), rebuild as a job |
| `GET /api/v1/b/{b}/complete`, `GET .../search/related`, `POST .../search/classify` | completion of words, titles, tags, people, sections, values; related records; section and tag proposals |
| `GET`, `PUT /api/v1/b/{b}/palette/recents` | the palette recents, in memory only |
| `GET /api/v1/search?from=` | search across the unlocked bases the window may see |
| `GET /api/v1/events` | server-sent events: `change`, `heartbeat`, `lock`, `wipe`, `job` |

The Notebook kinds are `pages`, `journal`, `tasks`, `media`, `bookmarks`, `snippets`, `tables`, `templates` and `calendar`. A `kind` is `[a-z0-9_]{1,32}`; an `id` is `[A-Za-z0-9._-]{1,128}` and does not start with `.`.

## Errors {#errors}

| Status | Code | When |
|---|---|---|
| 400 | `api.bad_request`, `storage.invalid_kind`, `storage.invalid_id` | bad body, id, kind, `If-Match`, `limit` or cursor |
| 400 | `notebook.invalid`, `notebook.limit`, `notebook.unknown_kind` | a Notebook record refused (fields, limits, kind) |
| 400 | `storage.invalid_cursor` | cursor not issued by the server |
| 400 | `search.invalid_query`, `search.invalid_cursor` | a query that breaks a rule (length, words, tags, control character); a cursor of another query |
| 409 | `search.rebuild_busy` | a rebuild of the index already runs |
| 503 | `search.index_damaged` | the index is damaged; a writable base starts a rebuild |
| 401 | `server.unauthorized` | no valid session cookie |
| 403 | `server.bad_host`, `server.bad_origin`, `server.bad_ticket`, `storage.read_only` | request refused |
| 404 | `server.not_found`, `api.base_not_found`, `storage.not_found` | unknown route, base or record |
| 409 | `storage.conflict` | `If-Match` older than the record (`info.rev` is the current one), or the proposed id is taken |
| 400 | `install.invalid_level`, `install.invalid_alias`, `install.invalid_passphrase` | a create refused: level rule of the mode, alias, passphrase (base64, 1 to 1024 bytes, not equal to the duress one) |
| 403 | `install.wrong_passphrase`, `install.level_refused` | wrong passphrase (`info.remaining` tries left, `null` without a limit); a non-Open base in the main app |
| 409 | `install.not_sealed`, `install.already_unlocked`, `install.unlock_busy`, `install.base_exists`, `install.sealed` | lock or unlock of an Open base, open of an encrypted one (use unlock), base already unlocked, unlock running, folder taken |
| 410 | `install.base_destroyed` | the self-destruct ran: this answer and every later one |
| 413 | `server.payload_too_large` | a passphrase body over 16 KiB |
| 428 | `api.precondition_required` | write without `If-Match` |
| 500 | `storage.io`, `server.internal` | internal failure, no detail sent |
| 503 | `server.too_many_streams` | a fourth event stream |

The web client relies only on the HTTP status and on `storage.conflict` (409). Nothing internal leaves the process in a 500.

## Events {#events}

`GET /api/v1/events` streams `change` (`{base, kind, id, op, rev, author}` after every committed write, `op` is `create`, `update`, `delete` or `revert`) and `heartbeat` every 15 seconds.

`lock {base}`: a base was locked (by the route, idle or the guard); the page showing it returns to the picker. `wipe {}`: everything sensitive is gone (no reason is sent); the page blanks and goes to `/neutral`. The sealed routes answer `Cache-Control: no-store`; a lock also sends `Clear-Site-Data: "cache", "storage"`. A sensitive base's passphrase is never in a string: the server streams the body of unlock and create into a locked buffer (`req.body` stays empty).
