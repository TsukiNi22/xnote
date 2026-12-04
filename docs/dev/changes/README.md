# CHANGELOG fragments

Each task writes its lines in `docs/dev/changes/<version>/<task>.md` (ex: `v1.1.0-pre/1.A.md`), never in `CHANGELOG.md`.
The `.Z` task of the milestone merges them into `CHANGELOG.md`, then deletes them.

- Same format as `CHANGELOG.md`: `### Added`, `### Changed`, `### Fixed`, `### Removed`.
- One line per change, the module first in backticks: `` - `storage`: revisions of every record ``.
