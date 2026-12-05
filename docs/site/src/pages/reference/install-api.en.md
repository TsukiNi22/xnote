+++
title = "Install API"
summary = "The M3 routes: install wizard, targets, jobs and the job event, launch, base scan and base settings, with their roles and errors."
section = "reference"
order = 6
keywords = "api install targets check jobs job sse event launch scan settings roles main launcher errors install.busy appRole payload"
+++

Full contract: [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 6, "Install, roles and settings". Every route is under `/api/v1`, follows the [conventions](page:api#conventions) and answers `no-store`.

## Routes {#routes}

| Route | Role | Does |
|---|---|---|
| `GET /session` | all | gains `appRole`: `main`, `launcher` or `serve` |
| `GET /install` | all | `{appRole, wizard, folder, portable, bases, binaries: {linux, windows}}`: what the wizard can copy |
| `GET /install/targets` | main | folders (`path`, `bases`, `exists`, `writable`), removable drives (`label`, `device`, `path`, `fs`, `freeBytes`, `totalBytes`) and the default |
| `POST /install/check` | main | validates a partial body without writing and without secrets; `{ok, target, warnings: [{code, detail}]}` |
| `POST /install` | main | runs the wizard as a job: 202 `{job, kind: "install"}` |
| `GET /jobs/{j}` | all | `{id, kind, state, progress, stage, result, error}` of a job (404 when unknown) |
| `POST /jobs/{j}/launch` | main | starts the copy the finished job wrote (the client sends no path): 202 `{launched: true}` |
| `POST /bases/scan` | main | body `{path?}`: searches a folder or the usual places, joins what it finds to the catalog and lists it |
| `GET`, `PUT /bases/{b}/settings` | all | alias, display name and failure limit; `PUT` only when `editable` |

## POST /install {#install}

```text
{ "target": {"kind": "folder" | "removable", "path": "<absolute folder>"},
  "os": "linux" | "windows" | "both", "overwriteBinaries": false,
  "mode", "preset", "encrypted", "sensitive",       // as POST /bases
  "name", "owner", "alias", "theme", "displayName", "displayNameAck",
  "passphrase": "<base64>",                         // encrypted levels, streamed into a locked buffer
  "duress": {"passphrase": "<base64>", "action": "decoy" | "wipe"},
  "maxFailures": 5 }                                // 0 to 50
```

The same rules and errors as `POST /bases`. The base is created, saved and closed at once; nothing is registered as open. A failed job removes what it wrote. One job at a time.

## The job event {#job}

The job streams `job {id, kind, state, progress, stage}` on `GET /api/v1/events`:

| Member | Values |
|---|---|
| `state` | `running`, `done`, `failed` (the last event is one of the last two) |
| `progress` | 0 to 100 |
| `stage` | `folder`, `linux`, `windows`, `base`, `key` (the Argon2id derivation, encrypted bases only), `sync` |

`GET /jobs/{j}` adds `result {target, binaries: [{os, path, skipped}], base: {alias, displayName, mode, level, folder}, launch}` when done, and `error` (the usual shape, `info.stage` for an I/O failure, never a path or a secret) when failed. Only the last install job is kept until the app ends.

## Settings {#settings}

`GET /bases/{b}/settings` gives `{alias, displayName, maxFailures, editable, lockReason}` (it also works on a locked base). `PUT` takes `{alias?, displayName? (text or null), displayNameAck?, maxFailures?}` and answers the new `GET` shape.

## Errors {#errors}

| Status | Code | When |
|---|---|---|
| 400 | `install.invalid_target` | a target that is not absolute, not writable, not a listed removable drive, or a scan path that is not a readable folder |
| 400 | `install.invalid_alias`, `storage.invalid_spec` | an alias or a failure limit refused |
| 403 | `install.role_refused` | a main-only route called from another role |
| 403 | `install.settings_locked` | a settings change from the main role |
| 403 | `storage.read_only` | settings of a read-only open |
| 404 | `server.not_found`, `api.base_not_found` | unknown job or base |
| 409 | `install.busy` | an install is already running |
| 409 | `install.binary_missing` | the payload of the asked system is absent (`info.detail`: `linux` or `windows`) |
| 409 | `install.launch_refused` | the job is not a finished install, or its binary is gone |
| 409 | `install.alias_taken`, `install.not_sealed` | a rename onto a used alias; settings of an Open base |
| 410 | `install.base_destroyed` | the base self-destructed |
| 423 | `api.base_locked` | settings of a locked base |
| 500 | `install.io` | a copy or a write failed (no detail sent) |
