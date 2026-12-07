+++
title = "Storage"
summary = "The base folder, its SQLite file, revisions, edges and the single writer thread."
section = "reference"
order = 3
keywords = "storage base folder sqlite wal lock migration schema records revisions revert history edges backlinks worker"
+++

## Base folder {#folder}

| Path | Holds |
|---|---|
| `<base>/base.xnote` | the SQLite file (Open base, WAL mode) |
| `<base>/blobs/` | media and documents |
| `<base>/base.prev` | backup made before migrating an older base |
| `<base>/.lock` | the running core: PID and a random token |

One core per base folder: a second open fails with `storage.base_locked`. A base can be opened read-only (every write answers 403 `storage.read_only`).

## Schema and migrations {#schema}

The schema is a list of numbered migrations (`PRAGMA user_version`, one transaction each). Migration 1 creates `meta`, `records`, `revisions` and `edges`; migration 2 the `blobs` table; migration 3 the search index (FTS5 tables and their triggers), left empty and filled in the background by the worker of a writable base, resumable after a stop ([Search](page:search#building)). A base written by a newer xnote is refused with `storage.schema_too_new`.

## Records and history {#records}

- A record is a JSON document keyed by kind and id (a client id is kept, else a ULID), listed in creation order with cursor pages.
- A write names the revision it read: a stale one fails with `storage.conflict`. A delete is soft; the same id can be created again with its history.
- Every write stores a full revision with its author and the AI tag. Reverting writes a new revision (a deleted record can be reverted too); old revisions can be purged (see [History](page:history-and-trash#purge)). Files are stored apart from the records, see [Blob format](page:blob-format#layout).

## Edges and the writer {#edges}

Edges link kind + id pairs, and the target may not exist yet: `[[links]]` of a Notebook page become edges, and backlinks read them back. Every base has a single writer thread (`BaseWorker`): jobs run in order, results and errors come back through futures, and each committed write is sent to the listeners (the `change` events).
