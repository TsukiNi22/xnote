+++
title = "JSON API"
summary = "Summary of the /api/v1 conventions, record routes, errors and events; the full contract is ARCHITECTURE section 6."
section = "reference"
order = 2
keywords = "api json rest records routes if-match revision patch cursor limit fields errors status codes events sse conflict 409"
+++

Full contract: [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 6. This version serves the routes below.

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
| `GET /api/v1/session` | role, version, language, flags of the open base |
| `GET /api/v1/bases` | the bases of the install |
| `GET`, `POST /api/v1/b/{b}/{kind}` | list with cursor, create with an optional client id |
| `GET`, `PUT`, `PATCH`, `DELETE /api/v1/b/{b}/{kind}/{id}` | read, replace, merge patch, delete |
| `GET /api/v1/events` | server-sent events: `change`, `heartbeat` |

The Notebook kinds are `pages`, `journal`, `tasks`, `media`, `bookmarks`, `snippets`, `tables`, `templates` and `calendar`. A `kind` is `[a-z0-9_]{1,32}`; an `id` is `[A-Za-z0-9._-]{1,128}` and does not start with `.`.

## Errors {#errors}

| Status | Code | When |
|---|---|---|
| 400 | `api.bad_request`, `storage.invalid_kind`, `storage.invalid_id` | bad body, id, kind, `If-Match`, `limit` or cursor |
| 400 | `notebook.invalid`, `notebook.limit`, `notebook.unknown_kind` | a Notebook record refused (fields, limits, kind) |
| 400 | `storage.invalid_cursor` | cursor not issued by the server |
| 401 | `server.unauthorized` | no valid session cookie |
| 403 | `server.bad_host`, `server.bad_origin`, `server.bad_ticket`, `storage.read_only` | request refused |
| 404 | `server.not_found`, `api.base_not_found`, `storage.not_found` | unknown route, base or record |
| 409 | `storage.conflict` | `If-Match` older than the record (`info.rev` is the current one), or the proposed id is taken |
| 428 | `api.precondition_required` | write without `If-Match` |
| 500 | `storage.io`, `server.internal` | internal failure, no detail sent |
| 503 | `server.too_many_streams` | a fourth event stream |

The web client relies only on the HTTP status and on `storage.conflict` (409). Nothing internal leaves the process in a 500.

## Events {#events}

`GET /api/v1/events` streams `change` (`{base, kind, id, op, rev, author}` after every committed write, `op` is `create`, `update`, `delete` or `revert`) and `heartbeat` every 15 seconds.
