+++
title = "Development"
summary = "Build modes, tests, the Windows build, the layout of the sources, the workflows and how a version is released."
section = "resources"
order = 2
keywords = "development build make debug asan optimized tests ctest gtest windows mingw wine sources layout hook xstyle workflows release tag pre-release version changelog docs site"
+++

## Build {#build}

```bash "Terminal"
make                                                 # configure & build into build/ (./xnote at the root)
make debug                                           # Debug build (-g -ggdb3)
make asan                                            # AddressSanitizer build
make optimized                                       # Optimized build
make release                                         # Debug, Asan & Optimized builds
make package                                         # RPM / DEB / Arch packages of every variant
cmake --build build --target get_unregistered_files  # .cpp files missing from SRC / SRC_SHARED
```

> [!NOTE]
> Every new `.cpp` goes in `SRC` (executable only) or `SRC_SHARED` (executable and tests) of the `CMakeLists.txt`.

## Tests {#tests}

```bash "Terminal"
make tests                                # Debug + BUILD_TESTS=ON, then ctest
./unit_tests                              # the GoogleTest binary, at the root
```

## Windows {#windows}

Cross compiled from Linux with MinGW-w64 (`mingw64-gcc-c++ mingw64-libutils` on Fedora):

```bash "Terminal"
scripts/deps.sh all
cmake -S . -B build -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_STATIC_DEPS=ON && cmake --build build --target xnote --parallel 2   # Linux ./xnote
cmake -S . -B build-windows -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_STATIC_DEPS=ON -DXNOTE_PAYLOAD="$PWD/xnote"
cmake --build build-windows --target xnote --parallel 2   # ./xnote.exe at the root
WINEPATH=/usr/x86_64-w64-mingw32/sys-root/mingw/bin wine ./xnote.exe --help
scripts/bundle_windows.sh --build build-windows --payload xnote   # dist/xnote-windows-x64.zip, --installer for the setup
```

The Windows packages need `WebView2Loader.dll`: the configure downloads the pinned NuGet package `Microsoft.Web.WebView2` (network, SHA-256 checked); `-DXNOTE_WEBVIEW2_LOADER=<path>` uses a local copy instead.

## Sources {#layout}

| Path | Content |
|---|---|
| `src/xnote/` | sources by module: `core` (`App`, command line, run loop), `storage`, `server`, `api`, `notebook`, `ui`, `window` |
| `include/xnote/` | headers; `exception/` is generated from `cmake/config/exceptions/` |
| `tests/xnote/` | unit tests (GoogleTest), one folder per module |
| `web/` | the UI: `js/core/<domain>/`, `js/views/<mode>/<domain>/`, node tests in `tests/<mode>/` |
| `cmake/` | exception codes, packaging (CPack, Arch), MinGW-w64 toolchain |
| `docs/site/` | sources of this site (Markdown + `gen/`) |

## Pre-commit hook {#hook}

`.githooks/pre-commit` checks the staged lines with [xstyle](https://github.com/TsukiNi22/xstyle): a `major` issue refuses the commit, a `minor` one is a warning; without xstyle it only warns. A new clone enables it with `git config core.hooksPath .githooks`; `git commit --no-verify` (or `XSTYLE_HOOK=0`) skips it once.

## This site {#docs}

```bash "Terminal"
python3 ~/.claude/skills/better-html-doc/scripts/build_site.py --site docs/site --out docs
```

The pages are written in `docs/` and published on `gh-pages` by `Docs - Pages (CD)` at the next push. `docs/graph.html` refreshes itself from the repository.

## Workflows and releases {#workflows}

| Workflow | Does |
|---|---|
| `Dispatch (CI/CD)` | on every push of `main` or a tag `v*` (not `*.md` / `*.txt` / `docs/` only, a `CMakeLists.txt` or `cmake/` change always counts): decides what runs |
| `Lint (CI)` | `shellcheck`, `actionlint` and `xstyle` on every push of `main` |
| `Unit Tests (CI)` | Linux Debug then AddressSanitizer, Windows under `wine`: always first |
| `Build (CI)` | build check (Linux and Windows) when no package is built |
| `Build - Packages (CI/CD)` | RPM / DEB / Arch (+ `mingw64-`) packages, signed and published on `gh-pages` |
| `Release - GitHub (CD)` | the GitHub release of a stable tag, from its section of `CHANGELOG.md`, packages attached |
| `Docs - Pages (CD)` | copies `docs/` on `gh-pages` |

The version is the one of `project(... VERSION X.Y.Z)` in the `CMakeLists.txt`; a tag whose version differs is refused. A tag `vX.Y.Z` (its `## vX.Y.Z - date` section must exist in `CHANGELOG.md`) builds the stable packages and the release; a tag `vX.Y.Z-<suffix>` or a commit with `[build]` the `-pre` packages; `[ignore]` skips the CI.
