+++
title = "History, revert, trash and purge"
summary = "Reading old versions of a record, reverting like git, restoring deleted records, and purging old revisions for good."
section = "guide"
order = 14
keywords = "history revisions versions diff revert restore trash deleted purge vacuum plan job backup compaction"
+++

Every write keeps a full revision with its author and date. Nothing is lost by editing or deleting a record.

## History {#history}

On a page, a snippet or a journal entry, the history drawer lists the versions newest first, shows the lines that changed and can read any version. A deleted record keeps its history.

## Revert {#revert}

Reverting writes a new revision with the data of an older one, like `git revert`: the history is kept, and the revert is marked as such. The old data must still pass the current rules; if not, nothing is written. The links of the record are indexed again, so missing pages become pages again. A revert needs the revision you are looking at, so a record changed meanwhile gives a conflict instead of overwriting.

## Trash {#trash}

A deleted record goes to the trash, listed newest first, by kind if you like. Restoring brings it back with its last data. A deleted table brings its rows back with it (a row deleted in the very same millisecond as its table comes back too).

## Purge {#purge}

Old revisions can be removed for good, from the base settings of a real server. A purge removes either the revisions before a date, or all but the newest N of each record, optionally for some kinds only, and optionally empties the trash and the backup copy kept from the last migration (`base.prev`). The latest revision of every record is always kept, and so is the one before a deletion unless the trash is emptied.

1. Ask for the plan: how many revisions and records would go, the file size now, and whether a backup copy exists. Nothing is written.
2. Confirm. The purge runs as a job with progress, in the stages revisions, trash, files, compaction and save.
3. The base is compacted (`VACUUM`); on an Open base the write-ahead log is truncated too, and on a sealed base the file is saved again.

A purge needs write access, and only one runs per base. Files no record or kept revision uses are removed (the result says how many; a file uploaded in the last 24 hours is kept). A sealed file never shrinks below about 2 MiB. Locking during a purge keeps the batches done and ends the job as failed; a panic wipe saves nothing. The file is always a whole old version or a whole new one.

> [!NOTE]
> A purge is final. Flash, copy-on-write file systems and snapshots can keep old blocks, see [Known limits](page:known-limits#limits).
