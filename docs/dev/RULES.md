# Rules of the implementation sessions

Every session that writes xnote code follows this page. The task, its owned paths and its needs come from
[ROADMAP.md](ROADMAP.md); the design from [ARCHITECTURE.md](ARCHITECTURE.md).

## 1. Before starting
- Skills to invoke: `full-permission` (scope: the task on `main` of xnote), `cpp-style`, `cpp-class`, `cpp-comments`,
  `cmake-style`, `libutils` (+ `libutils-exception` for codes), `cpp-tests`, `git-conventions`, `memory-guard`.
- Web tasks add `coding-style` (JavaScript) and keep the rules of `docs/dev/UI.md` (graphite look, focus, layout).
- Doc work adds `readme-style`, `docs-update` and `better-html-doc` (the site in `docs/site`).
- Real binaries only: `\git`, `\ls`, `command mkdir`, `command curl`. `git`, `curl`, `mkdir`, `sh`, `sudo`, `vi`, `vim`,
  `nano` and `nvim` are aliased to a screen lock; `ls` is aliased too.
- Never kill, stop or signal an xcluster process. To run xnote, start your own instance (own port, own temporary base)
  and signal only its exact PID.
- Fake data only: `*.example`, `example.org`, 192.0.2.0/24, 198.51.100.0/24, 555 numbers.
- Nothing from the "PAUL BASATA" key or the QuickN app, not even a name.

## 2. Workspace
Every session works in the shared checkout `~/personal_delivery/xsuite/xnote`, on `main`. Other sessions edit it at the
same time.
- Never switch branch, stash, reset, clean or checkout a path you do not own.
- Never stage with `git add -A` or `git add .`: commit by path (section 6). A path staged by another session is theirs.
- Own build folders only: `build-<task>`, `build-<task>-asan`, `build-<task>-w` (ex: `build-storage`).
- Edit only the paths your task owns. A change needed elsewhere goes to the global session, which asks the owner.
- `CHANGELOG.md`, `README.md`, the version line, `docs/site/**` and the built `docs/*.html` belong to the `.Z` task.
- An interface header another task uses changes only with a note in your report (who is affected).

## 3. Code
- C++20 in the user's style; `xstyle --rtk <changed paths>` before each commit, `xstyle --rtk --fix` for the fixable
  rules. The pre-commit hook runs xstyle too: never `--no-verify`.
- New classes through `cpp-class` (header layout, empty bodies first), each `.cpp` added to `cmake/sources/<module>.cmake`.
- libutils first (its "Use libutils instead of rewriting it" table); errors are libutils exceptions with the codes of
  `cmake/config/exceptions/<module>.json`.
- Secrets live only in `crypto::SecureBuffer`: never in a `std::string`, a log, an exception message or a JSON list.
- Every crypto primitive, format and protocol is tested against published vectors (RFC, reference implementation),
  stored in `tests/fixtures/`.
- Every parser of outside input (HTTP, JSON, imports, archives, HTML) has limits: size, depth, count, time.
- Portable code: system calls through `utils::platform::`, `<windows.h>` before `<utils/utils.hpp>`, a platform-only
  file selected in CMake.

## 4. Tests
- GTest, one file per class or close group in `tests/xnote/<module>/`, listed in `cmake/tests/<module>.cmake`.
- Cover the default state, each public method, edge cases, exact exception codes, threads (with timeouts), wipe paths.
- A test that shows a bug stays failing and is reported.
- No network in unit tests; a local fake server when needed.
- Web: `node --test --test-concurrency=1 "web/tests/**/*.test.js"` for every change of `web/` (Node 22 needs the quoted glob).
- Windows: a task touching platform code, the window, processes, files or sockets builds the MinGW target too. Its
  tests run under wine before the last push.

## 5. Builds on a low-RAM machine
The PC has 15 GB and often less than 3 GB free. One build at a time, machine-wide.
```bash
free -h | head -2      # less than 1.5 GiB available: wait, do not start a build
xcluster-run -- nice -n 19 cmake -S . -B build-<task> -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
xcluster-run -- nice -n 19 cmake --build build-<task> --parallel 2
xcluster-run -- nice -n 19 ctest --test-dir build-<task> --output-on-failure --timeout 60
```

- Every compile, test run and deps build goes through `xcluster-run --` (the job queue). Without it: `nice -n 19`,
  `--parallel 2` at most, and no other build of yours running.
- A dedicated build folder per session: `build-<task>`, `build-<task>-asan`, `build-<task>-w`.
- ASan (`-DCMAKE_BUILD_TYPE=Asan`) never runs beside another build: once per task, at the end, alone in the queue.
- Windows cross build, at the end of a task that needs it (libutils for MinGW must be installed: else ask the
  global session):
  ```bash
  xcluster-run -- nice -n 19 cmake -S . -B build-<task>-w -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
  xcluster-run -- nice -n 19 cmake --build build-<task>-w --parallel 2
  WINEPATH=/usr/x86_64-w64-mingw32/sys-root/mingw/bin xcluster-run -- ctest --test-dir build-<task>-w --output-on-failure --timeout 120
  ```
- The static deps prefix (`~/.cache/xnote-deps`) is built once, by task 2.F: other sessions reuse it, never rebuild it.
- Wait for a job with its notification (`job_wait`), not by polling. Delete your build folders when the task ends.

## 6. Commit, push, tag
- One logical change per commit, title only, English: `type(scope): message` (`git-conventions`), the scope is the
  module (`storage`, `crypto`, `web`...).
- The trailer of this repository closes the message: `Co-Authored-By: Claude <model> <noreply@anthropic.com>`.
- Commit by path, never `git add -A`:
  ```bash
  \git commit -m "feat(storage): add the revisions and the revert of a record" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" -- include/xnote/storage src/xnote/storage tests/xnote/storage
  ```
- Push after each green batch (build, tests, xstyle): `\git push origin main`.
- Local `main` behind `origin/main` (a push from another clone): `\git fetch origin && \git merge --ff-only origin/main`.
- A rejected push or a refused fast-forward goes to the global session. No rebase, stash or merge commit.
- Never force-push, never rewrite a pushed commit.
- A push that breaks the CI is fixed by the same session at once.
- No CI keyword from a task session (`[build]`, `[release]`, `[ignore]`). Tags only by the `.Z` task (ROADMAP section 3).
- CHANGELOG lines go to `docs/dev/changes/<version>/<task>.md`, in the CHANGELOG format:
  ```markdown
  ### Added
  - `storage`: revisions of every record, revert and history routes
  ```
- Never commit secrets, real data, build folders or generated files.

## 7. Done and report
A task is done when:
- Linux Debug builds and its tests pass; ASan passes for `crypto`, `storage`, `transfer`, `server`;
- the Windows build passes when section 4 asks for it;
- xstyle is clean on the changed paths; the fragment is written; `docs/dev/*.md` follows any contract change;
- everything is pushed and the build folders of the task are deleted.

The report to the global session is compact `key: value` lines. It gives the task, the commits (hash and title), the
tests (Linux, ASan, Windows, web), the interface changes with who they affect, and the open issues.
