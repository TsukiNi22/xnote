# xnote

> [!TIP]
> Documentation [TsukiNi22/xnote](https://tsukini22.github.io/xnote/docs/): getting started, the local server, the API, the storage and the interactive project graph.

Local notebook app (Notebook, Profiler and Vault in one binary) whose data stays in a folder on your machine, in the clear or in a sealed (encrypted) file. This is a pre-release: the three modes work, in their own window, in the terminal (Notebook) or from a paired device; see the [roadmap](docs/dev/ROADMAP.md).

C++20 executable built with CMake, `clang++`, ccache and [libutils](https://github.com/TsukiNi22/libutils); the exception codes are generated from JSON.
Generated from [cpp_project_template](https://github.com/TsukiNi22/cpp_project_template): Linux and Windows (MinGW-w64 cross compilation) builds, RPM / DEB / Arch (pacman) packages and the libutils workflows.

### Table of Contents
 - [Features](#features)
 - [Known limits](#known-limits)
 - [Dependencies](#dependencies)
 - [Packages](#packages)
 - [Quick Setup - 1 (all)](#quick-setup---1-all)
 - [Quick Setup - 2 (Limited)](#quick-setup---2-limited)
 - [Usage](#usage)
 - [Windows install](#windows-install)
 - [Windows (cross compilation)](#windows-cross-compilation)
 - [Unit tests](#unit-tests)
 - [Pre-commit hook](#pre-commit-hook)
 - [Workflows/Release](#workflowsrelease)

## Features
- **Local server**: HTTP on `127.0.0.1` only (random or chosen port), a single-use launch ticket turned into a `HttpOnly` / `SameSite=Strict` cookie, strict `Host` / `Origin` checks, CSP and no CORS.
- **JSON API** (`/api/v1`): records by kind with revisions (`If-Match`), merge patch, cursor lists, server-sent events; contract in [ARCHITECTURE](docs/dev/ARCHITECTURE.md) section 6.
- **Storage**: a base is a folder (`base.xnote`, SQLite in WAL mode, plus `blobs/` and a `.lock`), numbered migrations (2: the `blobs` table, 3: the search index), full revision history with revert, edges and backlinks, one writer thread.
- **Notebook**: validated pages, journal (one entry per day), tasks (done date, priority, filters), calendar (events, tasks due and journal days of a range), bookmarks, snippets and templates (`{{title}}`, `{{date}}`, `{{time}}`, `{{week}}`, `{{author}}`), `[[links]]` turned into edges, backlinks; the content languages and the default author are kept per base.
- **Files and media**: a base stores files up to 4 GiB (png, jpeg, webp, avif, gif, mp4, webm, ogg, mov, mp3, flac, wav, m4a, opus, pdf, glTF, OBJ, STL), streamed in and out with `Range`; svg, html and scripts are refused. A sealed base encrypts every file under its own key, a restricted one also pads it (Padme). The viewers (PDF.js, three.js) are vendored and run from the app's own origin, with no script in a PDF: the PDF viewer shows page by page (previous / next), the 3D viewer takes glTF / GLB, OBJ and STL with auto-rotate and a download button (a download link when there is no WebGL). The blob routes also work on a base opened from the command line or with `--demo`; `xnote --licenses` lists PDF.js, its fonts and three.js.
- **Tables**: typed columns (11 types), table / cards / kanban / calendar views, one record per row (20 000 rows per table), typed filters, stable sorts, groups and sums computed by the server, bulk column changes with a dry run.
- **Graph**: one graph of the base on the shared renderer (pages, orphans, missing pages, journal, sections, tags, media, tasks, calendar, templates, bookmarks, snippets, table rows), filters, around a node, categories only.
- **History, trash and purge**: every record keeps its revisions; a version is read, diffed and reverted (a revert is a new revision), a deleted record is restored from the trash, and old revisions and the trash can be purged (a plan first, then a job with progress and a `VACUUM`; it also removes the files no record refers to and says how many).
- **Search**: full-text search of a base in its own SQLite (FTS5), kept by triggers on every write; typo tolerant (prefix, substring, glued words, typos by c2dmp, French phonetic key), five tiers then BM25, highlights, facets by kind and tag, "did you mean" and completion of words, titles, tags, people, sections and values; related records and section / tag proposals; search across the unlocked bases a window may see (an Open base never sees a sensitive one). The command palette (`Ctrl+K`, `/`) and the search fields of the views ask the server. An upgraded base gets its index in the background: search works at once and says how far the index is.
- **Web UI** embedded in the binary (or served from a folder with `--web-dir`), English and French, Graphite themes.
- **Vault**: typed secrets (accounts, TOTP, API keys, SSH / GPG keys, seeds, cards, Wi-Fi, notes) on an encrypted base, revealed one at a time, with TOTP codes, a health audit and a generator (passwords, passphrases, tokens, SSH keys, hash chains).
- **Profiler**: entities, relations, events and sources with their reliability; "go to" a date or an age, answers, a one-page sheet and a text tool.
- **Import, export, migration**: per mode (xnote, JSON, Markdown, HTML, PDF, Obsidian, KeePass, Bitwarden, 1Password, Proton Pass, CSV, GraphML, GEXF, AI compact), in zip, 7z or tar, encrypted with a passphrase.
- **Network**: every request direct, SOCKS5 or Tor, private addresses refused; link checks and a cleaned reader, web search and lookups.
- **Server mode** (`serve --lan | --tailscale`): a paired device (short code, QR) uses xnote through a tunnel encrypted inside the page.
- **MCP server**: off until enabled; five read / write / propose modes for an AI assistant, with a log and an inbox.
- **Demo**: `--demo` opens a temporary base of fake data, deleted at exit.
- **Bases picker**: the bases next to the binary and in the install folder are listed without being opened (alias or display name, mode, level, locked / open / read-only); a base the main application refuses is flagged.
- **Levels**: Open (clear SQLite folder), Encrypted (sealed file, passphrase), Restricted (encrypted and sensitive: lives only in locked RAM, nothing in the browser storage, wiped on every trigger). Notebook is Open only, Vault is encrypted at least, Profiler takes any level.
- **Sealed bases**: one `base.xnote` file, AES-256-GCM, Argon2id passphrase key, Padme padding, the image kept in memory only; the real name stays encrypted behind a generated alias (`Otter`, `Otter (2)`...), a display name in clear needs an explicit acknowledgement.
- **Install folder**: `--bases-dir`, else a `bases` folder next to the binary, else `$XDG_DATA_HOME/xnote/bases` (`%LOCALAPPDATA%\xnote\bases` on Windows); with no base open, xnote starts on the picker.
- **Open**: an Open base is opened from the picker, also read-only (`POST /bases/{b}/open`).
- **Create, unlock, lock**: the passphrase goes from the field to the server as base64 and into a locked, zeroed-on-free buffer; Lock saves, zeroes every secret and returns to the picker; a base can be opened read-only.
- **Panic**: `Esc` three times (or `POST /panic`) wipes every unlocked sensitive base without a final save, drops the session and blanks the page on a neutral address.
- **Failure counter and self-destruct**: written before each key derivation; at the limit (default 5, 0 = none) both key slots are overwritten and the files removed.
- **Duress passphrase**: opens a credible decoy base (`decoy`) or destroys the real one and opens an empty one (`wipe`), with no flag or timing hint.
- **Protections** (`--heartbeat-ttl`, 2 to 600 s, default 20) while a sensitive base is unlocked: page heartbeat, idle timeout, sleep / hibernation, screen lock and unplugged medium all wipe or lock; no core dump, no error report, locked memory.
- **Static OpenSSL**: the release packages link OpenSSL 3.5 LTS and zlib statically (`-DXNOTE_STATIC_DEPS=ON`).
- **App window** (`--window auto|webview|app|browser|none`): WebKitGTK 6.0 / 4.1 on Linux (loaded at run time, nothing linked) and WebView2 on Windows, an ephemeral session with no cache, cookie or storage on disk; else a Chromium-like or Edge `--app` window on a RAM profile wiped at close; the default browser only for a non-sensitive base (a plain base or the demo); with nothing usable the address is printed. The window child dies with xnote.
- **Install wizard** (main app): installs a base in a folder or on a removable key with `xnote` and / or `xnote.exe` beside it, with the mode, level, alias or display name, passphrase, duress passphrase and failure limit; the real progress is shown, the base is closed at once and the new copy is launched from the wizard.
- **Roles**: the main app (a package install, no base next to the binary: wizard and discovery of Open bases), the launcher (a copy in an install folder, a base given on the command line or `--demo`: the picker and the bases of that install) and `serve`. Decided once at launch.
- **Discovery of bases**: the main app searches the usual places or a chosen folder; Open bases open, sealed ones are shown with the warning and never opened.
- **Settings lock and rename**: alias, display name and failure limit of a sealed base change only from the launcher, with the base unlocked; level and mode never change.
- **Terminal UI** (`--tty`): the picker, unlock (no echo), Notebook pages (list, filter, read, create, edit), lock, settings and help, in English and French, 5 styles (rounded, rails, powerline, plain, phosphor), 16 / 256 / true color and `NO_COLOR`, mouse, resize, Linux and Windows consoles; `Esc` x3 is the panic key and every guard trigger erases the screen and its scrollback; the terminal also has the install wizard, the discovery of bases and the settings of an unlocked base. An Open base is edited in `$VISUAL` / `$EDITOR`, an encrypted one only in the in-terminal editor (no file).
- **One front-end choice**: a forced `--tty` wins over `--window` (a note on stderr); with no webview and no Chromium / Edge, a sensitive base opens the terminal UI when stdin and stdout are a terminal, else the address is printed; a launcher refuses the default browser when any base of its install is not Open, unreadable, or the install is empty. The web and the terminal share one open base: joining an unlocked row, locking from either side locks both.
- **Second launch**: starting the same install again raises the running window (webview, Chromium `--app`) or says to switch to the running copy (browser, terminal); not for `serve`, `--demo` or an address-only run. A 0600 record and a lock in a per-user runtime folder, loopback and a token; an empty `.lock` file stays after exit, by design.
- **Both binaries in every package**: the Linux and the Windows packages carry `xnote` and `xnote.exe` (and `WebView2Loader.dll` beside `xnote.exe`) so the wizard can copy either one (see [Packages](#packages)).

> [!NOTE]
> The portable `xnote` binary of the releases and the server mode have not been tried on real devices yet.

## Known limits

> [!WARNING]
> A sealed base protects a copy of the file, not a compromised running machine (keylogger, root). Details: [Known limits](https://tsukini22.github.io/xnote/docs/known-limits.html).

- **Locked memory**: pages stay out of the swap only within `RLIMIT_MEMLOCK` (often 8 MiB; 64 KiB in containers). Past it they are zeroed and kept out of core dumps but may be swapped: raise the limit or use an encrypted swap.
- **Socket buffer**: the HTTP library reads the first bytes of a passphrase request through a 4 KiB buffer that is freed without zeroing.
- **Flash, SSD, btrfs**: wear leveling, copy-on-write (btrfs, ZFS, APFS) and snapshots can keep old slot bytes after a self-destruct or a duress wipe; they still need the passphrase and the Argon2id cost.
- **Offline copy**: the failure counter does not stop guessing on a copy of the file; only the passphrase strength and Argon2id do.
- **Two copies** of a file taken at different times show which region changed.
- **Decoy**: credible only when it is filled and used like a real base.
- **Open base of level 2**: sensitive but not encrypted.
- **Open base lock**: it stays open until the app ends; its lock answers 409.
- **Windows**: only a real Windows run can confirm the WebView2 window, Edge `--app`, the job-object kill at exit, `on_console_close` (console close, logoff, shutdown) and the breakaway of the wizard launch; until then they are checked under wine only.
- **WebView2 loader**: `WebView2Loader.dll` is a file next to `xnote.exe`; without it or without the Evergreen runtime the Windows app uses Edge `--app`, then the browser (a built-in loader was not vendored).
- **No webview, no Chromium / Edge**: for a sensitive base xnote opens the terminal UI when on a terminal, else prints the address; it never uses the default browser (it keeps traces). A browser opened on an install of only Open bases stays open if a sealed base is then created from the picker.
- **Terminal UI gaps**: no full-text search (the title filter only), no page delete, history or links, no stored settings, and the terminal wizard has no duress passphrase, failure limit or alias at creation (the failure limit changes later in settings) ([TTY.md](docs/dev/TTY.md)).
- **Install job**: only the last install job is kept until the app ends.
- **Files in memory**: the plain chunks of a file pass through the HTTP library's string buffers (freed without zeroing), and the webview's media pipeline and PDF.js keep decoded content out of reach of xnote's zeroing; the reload on lock is the mitigation.
- **File traces**: the dates of the files in `blobs/` are visible; on an encrypted (not restricted) base the exact size of a file shows (plain size plus 28 bytes per MiB); flash, copy-on-write file systems and snapshots keep old blocks after an overwrite.
- **Duress base**: the blob files of both regions sit in one folder; the web shows a one-time notice before the first upload into such a base.
- **Notebook is always Open**: the Notebook routes are never served on a sealed base (Vault and Profiler keep their own kinds).
- **Fresh files**: a file nobody refers to yet stays 24 hours before a purge removes it.
- **PDF.js**: runs without the CJK maps and the WebAssembly image decoders; decoded pages and 3D meshes stay in the page until the lock reloads it.
- **Server mode**: the page travels over plain HTTP (an active attacker on the network could change it); requests and files over 16 MiB are refused, and large media have no seeking.
- **MCP**: Notebook bases only.
- **Restore of a table**: a row deleted in the same millisecond as its table comes back when the table is restored.
- **Tables**: 20 000 rows per table.
- **Search**: after the upgrade of a big base, the index is built in the background (about 1 ms a record): until then a search can miss records, and its answer says so with the progress. A list filter shows at most the 500 best rows; a row of another base in the palette needs that base opened first.

## Dependencies

> [!CAUTION]
> The MIT license of this project ([LICENSE](LICENSE)) only applies to the code of `xnote` itself, not to its dependencies.
>
> c2dmp (libutils) is licensed to `xnote` under MIT for use within `xnote` only; elsewhere it stays CC BY-NC-SA 4.0 ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).

| Name + Link | Status | Last Update |
| ----------- | ------ | ----------- |
| [libutils](https://github.com/TsukiNi22/libutils) | ![CD - Dispatch](https://github.com/TsukiNi22/libutils/actions/workflows/dispatch.yml/badge.svg) | ![](https://img.shields.io/github/last-commit/TsukiNi22/libutils) |

| Name | Version | Fedora (`dnf`) | Debian/Ubuntu (`apt`) | Arch (`pacman`) |
| ---- | ------- | -------------- | --------------------- | --------------- |
| `clang++` / `cmake` | C++20 / `>= 3.20` | `clang cmake` | `clang cmake` | `clang cmake` |
| `python3` | `>= 3.8` | `python3` | `python3` | `python` |
| `libutils` | `5.x` (`>= 5.0.0`) | `libutils` | `libutils` | `libutils` |
| `libx` (app, design, net, security) | `0.8.x` | `libx` | `libx-dev` | `libx` |
| OpenSSL (dev builds; the release packages embed it) | `>= 3.2` (Argon2id) | `openssl-devel` | `libssl-dev` | `openssl` |
| zlib (only with the static deps) | `>= 1.2.13` | `zlib-devel` | `zlib1g-dev` | `zlib` |
| GoogleTest (tests only) | any | `gtest-devel` | `libgtest-dev` | `gtest` |
| MinGW-w64 (Windows only) | GCC `>= 13` | `mingw64-gcc-c++ mingw64-libutils mingw64-libx` | `g++-mingw-w64-x86-64` + libutils and libx built for MinGW | — |
| `ccache` **[OPTIONAL]** | any | `ccache` | `ccache` | `ccache` |

> [!TIP]
> libutils packages and source install: see the [libutils README](https://github.com/TsukiNi22/libutils#packages).

## Packages

> [!NOTE]
> Every package has a pre-release/unstable version named `<package_name>-pre`.
> The `-pre` packages are marked as obsolete by any release/stable package (without `-pre`) of the same version or higher.
>
> The same packages exist as RPM (Fedora), DEB (Debian/Ubuntu) and Arch Linux (pacman, `.pkg.tar.zst`): same names, content and dependencies (on Arch the libraries are in `/usr/lib`).

| File Name | Content |
| --------- | ------- |
| `xnote` | Install the default package (`xnote-op`) |
| `xnote-op` | Executable compiled with the optimization options |
| `xnote-db` | Executable compiled with the debug options (intended for debugging only) |
| `xnote-as` | Executable compiled with the asan options (intended for debugging only) |

> [!WARNING]
> The three variants install the same `/usr/bin/xnote`: only one of them can be installed at a time.

Every package carries both binaries, so the install wizard can copy the one of the other system:

| Package | Binary of the system | Binary of the other system |
| ------- | -------------------- | -------------------------- |
| Linux (RPM / DEB / Arch) | `/usr/lib/xnote/xnote` (`/usr/lib64/xnote` on Fedora), linked from `/usr/bin/xnote` | `/usr/lib/xnote/xnote.exe` |
| Windows (`mingw64-`) | `<dir>\xnote.exe` | `<dir>\payload\xnote` |

**Windows** (MinGW-w64 cross compilation, installed in the MinGW sysroot: `/usr/x86_64-w64-mingw32/sys-root/mingw` on Fedora, `/usr/x86_64-w64-mingw32` on Debian/Ubuntu): the same packages prefixed with `mingw64-` (ex: `mingw64-xnote`), without the `-as` variants (no AddressSanitizer with MinGW).

> [!NOTE]
> Building the Windows packages (and the Linux payload) downloads the `Microsoft.Web.WebView2` NuGet package at configure time (network, SHA-256 checked); `-DXNOTE_WEBVIEW2_LOADER=<path to WebView2Loader.dll>` uses a local copy instead.

> [!NOTE]
> The content of the packages is chosen at the top of the `CMakeLists.txt`: `XNOTE_KIND` (`binary`) sets the defaults of `XNOTE_PACKAGE_BIN` (executable), `XNOTE_PACKAGE_LIB` (library, `XNOTE_SHARED_LIB` for a `.so`) and `XNOTE_PACKAGE_DEV` (headers + CMake config), each one can be forced with `-D...=ON/OFF`.
> After a change, update `PACKAGE_BIN` / `PACKAGE_LIB` / `PACKAGE_DEV` in `.github/workflows/build.yml` and `build-packages.yml`.

## Quick Setup - 1 (all)
> Setup into `/usr/local`

### Clone the repository
```bash
git clone https://github.com/TsukiNi22/xnote.git
cd xnote
```

### Build & install
```bash
export BUILD_DIR=build
cmake -S . -B $BUILD_DIR -DCMAKE_BUILD_TYPE=Optimized
cmake --build $BUILD_DIR --parallel $(nproc)                       # ./xnote at the root
sudo cmake --build $BUILD_DIR --target install --parallel $(nproc) # /usr/local/bin/xnote
```

## Quick Setup - 2 (Limited)
> Setup into `/usr`

> [!WARNING]
> If during the installation using tools like `dnf`, `apt`... you see an `invalid hash` error, reset the cache of the tool or relaunch the `setup.sh` script.
>
> If the error still persists, it might be due to an error in the repository.

> [!WARNING]
> Restriction: `fedora-based (rpm)`, `debian-based (deb)`, `arch-based (pacman)`

> [!NOTE]
> The usage of `sudo` in the script can be removed with the `--no-sudo` argument.

Run the setup script directly, without cloning the repository. It registers the package repository (`gh-pages` branch) so the system package manager can install the packages:
1. Detect the distribution from `/etc/os-release` (`rpm`, `deb` or `arch` based).
2. `rpm`: add `/etc/yum.repos.d/xnote.repo` and import the GPG key.
3. `deb`: add the GPG key in `/etc/apt/keyrings/xnote.gpg`, the source in `/etc/apt/sources.list.d/xnote.list`, then `apt-get update`.
4. `arch`: add the GPG key to the pacman keyring (`pacman-key --add` + `--lsign-key`), the `[xnote]` repository in `/etc/pacman.conf` (`SigLevel = Required`), then `pacman -Sy`.
5. With `--install` only: install the package `xnote` (`--pre` for the unstable one, `--windows` for `mingw64-xnote`, rpm / deb only).

```bash
wget -qO- https://raw.githubusercontent.com/TsukiNi22/xnote/main/setup.sh | bash -s
```

or with `curl`:

```bash
curl -fsSL https://raw.githubusercontent.com/TsukiNi22/xnote/main/setup.sh | bash -s
```

| Argument | Effect |
| -------- | ------ |
| `--no-sudo` | Run without `sudo` (the script must already run as root) |
| `--install` | Also install the package (by default only the mirror & GPG key are setup) |
| `--pre` | Select the pre-release/unstable package (`xnote-pre`) |
| `--windows` | Select the Windows packages (`mingw64-xnote`, MinGW sysroot, rpm / deb only) |
| `-h`, `--help` | Display the usage |

## Usage

```bash
make                                                      # Configure & build into build/
make debug / asan / optimized                             # Build in this mode
make tests                                                # Build (Debug) and run the unit tests
make release                                              # Debug, Asan & Optimized builds
make package                                              # RPM / DEB / Arch packages of every variant
make install                                              # Install the current build (sudo make install)
make re                                                   # Full rebuild
make fclean                                               # Remove the build directory

export BUILD_DIR=build
cmake -S . -B $BUILD_DIR -DCMAKE_BUILD_TYPE=Debug         # Debug build (-g -ggdb3)
cmake -S . -B $BUILD_DIR -DCMAKE_BUILD_TYPE=Asan          # AddressSanitizer build
cmake --build $BUILD_DIR --target release                 # Debug, Asan & Optimized builds
cmake --build $BUILD_DIR --target install_release         # Install the three variants
cmake --build $BUILD_DIR --target package_release         # RPM / DEB / Arch packages of every variant (build/*.rpm, *.deb, *.pkg.tar.zst)
cmake --build $BUILD_DIR --target get_unregistered_files  # .cpp files missing from the SRC / SRC_SHARED lists

./xnote --help                                  # Generated help (libutils ArgParser)
./xnote -v debug                                # Verbose level: none|basic|advanced|debug
```

### Run xnote

```bash
xnote <folder>                    # app: open (or create) a base and show the UI in a window
xnote                             # app on the picker of the bases of the install folder (--bases-dir)
xnote --demo                      # app on a temporary base of fake data, deleted at exit
xnote <folder> --no-window        # print the launch address instead of opening a window
xnote <folder> --window app       # force a backend: auto, webview, app, browser or none
xnote --tty                       # terminal UI (same bases, same guard)
xnote serve <folder> [--port 8080] # the local server only, no window
xnote --web-dir web               # serve the UI from a folder (development)
xnote --version                   # version
xnote --licenses                  # third-party code and its licenses
```

| Argument | Content |
| -------- | ------- |
| `<folder>` | Base folder to open; a missing or empty folder becomes a new Notebook base named after it, a folder with other files is refused. Without a folder and without `--demo`, xnote starts on the bases picker; not usable with `--demo` |
| `serve` | Role: the server only, without a window |
| `--tty` | Role: terminal UI (needs a terminal; wins over `--window`; the web address is in its settings screen) |
| `--window <backend>` | `auto` (default), `webview`, `app`, `browser` or `none`; a sensitive base never gets `browser`; a forced backend that is missing is an error |
| `--no-window` | Same as `--window none`: print the launch address (`http://127.0.0.1:<port>/?ticket=...`) and wait for Ctrl+C or SIGTERM (clean stop, exit 0) |
| `-p`, `--port <port>` | Port of the local server, `0` (default) picks a random one |
| `--web-dir <folder>` | Serve the UI from this folder at each request instead of the embedded one |
| `--bases-dir <folder>` | Install folder where the picker looks for bases and creates new ones (else `bases` next to the binary, else the user data folder) |
| `--heartbeat-ttl <s>` | Seconds without a page heartbeat before a sensitive base is wiped, 2 to 600, `20` by default |
| `--demo` | Open a temporary Notebook base of fake data, deleted when xnote stops |
| `--licenses` | Print the third-party code and its licenses |
| `--version` | Print the version |
| `--completion bash\|zsh\|fish` | Print the completion script of a shell (`source <(xnote --completion bash)`) |
| `-v`, `--verbose <level>` | `none`, `basic` (default), `advanced` or `debug` |

> [!WARNING]
> The launch address holds a single-use ticket valid 30 seconds: open it once, on the same machine. The server listens on `127.0.0.1` only.

| Option | Default | Content |
| ------ | ------- | ------- |
| `XNOTE_KIND` | `binary` | Project kind (`binary`, `library`, `header-only`): defaults of the three options below |
| `XNOTE_PACKAGE_BIN` | `ON` | Build and package the executable (`xnote-op` / `-db` / `-as`) |
| `XNOTE_PACKAGE_LIB` | `OFF` | Build and package the library (`libxnote-op` / `-db` / `-as`) |
| `XNOTE_PACKAGE_DEV` | `OFF` | Package the public headers and the CMake config (`libxnote-dev`) |
| `XNOTE_SHARED_LIB` | `OFF` | Shared library (`.so` / `.dll`) instead of a static one |
| `XNOTE_STABLE_RELEASE` | `OFF` | Package channel: stable (`ON`) or pre-release `-pre` (`OFF`) |
| `BUILD_TESTS` | `OFF` | Build the unit tests (`unit_tests`, GoogleTest) |

| Path | Content |
| ---- | ------- |
| `src/xnote/` | Sources by module: `core` (`App`, command line, run loop), `storage`, `crypto`, `install`, `server`, `api`, `notebook`, `ui`, `guard`, `window`, `tty`, `install`, `tty` |
| `include/xnote/` | Public headers |
| `web/` | Web UI (JavaScript), its fake backend `web/demo/` and its node tests |
| `third_party/` | Vendored SQLite, yyjson, cpp-httplib and the WebView2 SDK header |
| `tests/xnote/` | Unit tests (one file per module) |
| `cmake/config/exceptions/*.json` | Project exception codes (`utils::exception::ExternalCode`) |
| `cmake/scripts/` | Exception header generator (`generate_exception_header.py`, `const.py`), `check_files.sh` |
| `cmake/toolchain/mingw-w64.cmake` | Windows cross compilation toolchain |
| `cmake/package/` | CMake package config (`find_package(xnote)`) and the CPack prefix of the Windows packages |
| `docs/` | HTML documentation site (built from `docs/site/`), `docs/dev/` design and rules |
| `include/xnote/exception/generated_external_exception_header.hpp` | Generated at build time from the JSON files (not committed) |

> [!NOTE]
> Every new `.cpp` must be added to the `SRC` (executable only) or `SRC_SHARED` (executable and library) list of the `CMakeLists.txt` (`get_unregistered_files` lists the missing ones).

## Windows install
> x86_64, Windows 10 1903 or later. From the files of a release:

- **Installer**: `xnote-windows-x64-setup.exe` (administrator; `Program Files\xnote`, Start menu, *Add or remove programs*; `/S` for a silent run). It refuses a folder holding other files; an update removes the files of the former version and the uninstaller the installed files only.
- **Portable zip**: unzip `xnote-windows-x64.zip` anywhere and run `xnote.exe`.

> [!WARNING]
> The files are not signed: SmartScreen says *Windows protected your PC*. *More info*, then *Run anyway*.

Bases, settings and tools stay in `%LOCALAPPDATA%\xnote` (and in a `bases` folder beside `xnote.exe` when there is one), an uninstall keeps them. The window needs the WebView2 runtime (part of Windows 11); else Edge `--app`, else the browser. Windows asks for the firewall at the first `serve`.

Different on Windows:

| Feature | On Windows |
| ------- | ---------- |
| Sensitive base in an Edge / Chromium `--app` window | Refused with a message (its profile would be on disk): WebView2 or `--tty` |
| WebKitGTK window | Linux only (WebView2 instead) |

## Windows (cross compilation)
> Build for Windows (x86_64) from Linux with the MinGW-w64 toolchain (`mingw64-gcc-c++ mingw64-libutils mingw64-libx`)

```bash
scripts/deps.sh all          # static zlib, OpenSSL, zstd, xz, libarchive, libharu, curl, lexbor, libevent, Tor (Linux and Windows)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_STATIC_DEPS=ON               # the Linux ./xnote, carried by the Windows files
cmake --build build --target xnote --parallel 2
cmake -S . -B build-windows -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_STATIC_DEPS=ON -DXNOTE_PAYLOAD="$PWD/xnote"
cmake --build build-windows --target xnote --parallel 2                                # ./xnote.exe
scripts/bundle_windows.sh --build build-windows --payload xnote                        # dist/xnote-windows-x64.zip (+ --installer: NSIS)
cmake --build build-windows --target package_release                                   # mingw64-xnote* RPM/DEB (MinGW sysroot)
```

> [!NOTE]
> No AddressSanitizer with MinGW: the `Asan` mode is built like `Debug`. Portable code only: system calls through `utils::platform::`, `<windows.h>` before `<utils/utils.hpp>`.

## Unit tests

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
cmake --build build --parallel $(nproc)                       # ./unit_tests at the root
(cd build && ctest --output-on-failure)
make tests                                                    # the three commands above
node --test --test-concurrency=1 "web/tests/**/*.test.js"        # web tests (Node 22)
```

## Pre-commit hook

A shared [xstyle](https://github.com/TsukiNi22/ai-utils) hook (`.githooks/pre-commit`) checks the staged lines at each `git commit` and refuses a `major` (or worse) issue. `setup.sh` already enabled it in this clone.

```bash
git config core.hooksPath .githooks   # once per new clone
git commit --no-verify                # skip the hook once (or XSTYLE_HOOK=0 git commit ...)
xstyle --fix --staged                 # fix what can be, then git add -u
```

## Workflows/Release
### Workflows
- `Dispatch (CI/CD)`: runs on every push (branch `main` or tag `v*`, not for `*.md` / `*.txt` / `docs/` only changes, a `CMakeLists.txt` or `cmake/` change always counts) and decides what to trigger from the ref / commit message
- `Lint (CI)`: runs on every push (not with `[ignore]`): `shellcheck` on the shell scripts, `actionlint` on the workflows, `xstyle` on the project (refuses a `major` issue)
- `Unit Tests (CI)`: builds and runs the unit tests, always first (Linux in the `unit-tests` image: Debug then AddressSanitizer, Windows in the `mingw64-unit-tests` image under `wine`, a test that hangs on exit retried once)
- `Build (CI)`: only builds the project (Linux in the `ci` image, Windows in the `mingw64-ci` image) and checks the outputs, without producing packages
- `Build - Packages (CI/CD)`: builds the packages (RPM/DEB/Arch: Linux in the `ci` image, Windows `mingw64-*` in the `mingw64-ci` image), signs them and publishes them on the `gh-pages` repository, only once each Linux package installs and serves a page in a clean container and `setup.exe` passes on `windows-latest`
- `Release - GitHub (CD)`: creates the GitHub release of a tag from its section of the `CHANGELOG.md` (`## [pre-release]` for a `-pre` tag without its own section) with the packages attached, once the packages are published
- `Docs - Pages (CD)`: copies `docs/` on the `gh-pages` branch on every push changing it (https://tsukini22.github.io/xnote/docs/)
- `Sync Packages (CD)` (on `gh-pages`): rebuilds the metadata and signatures of the package repository after a manual push on the branch

> [!NOTE]
> `Build (CI)` only runs when `Dispatch (CI/CD)` decides **not** to build the packages, to check that the code still compiles.

> [!IMPORTANT]
> The workflows need the repository variable `RUNNER` (`gh variable set RUNNER --body <runner>`), the containers `ghcr.io/tsukini22/ci`, `unit-tests`, `mingw64-ci`, `mingw64-unit-tests`, `package`, `git`, and the secrets `GPG_PRIVATE_KEY` (base64), `GPG_KEY_ID`, `GPG_PASSPHRASE` to sign and publish the packages.

> [!TIP]
> A commit containing `[ignore]` skips the whole CI.

### Pre-Release (unstable)
The pre-release of the packages (`<package_name>-pre`) is triggered by:
- a tag with a suffix, matching `vx.x.x-<suffix>` (ex: `v1.0.1-pre`, `x` = `major`, `minor`, `fix`)
- or a commit containing `[build]`

A tag `vx.x.x-<suffix>` also creates a GitHub pre-release, whose notes are its `## [vx.x.x-<suffix>]` section of the `CHANGELOG.md`, or else the `## [pre-release]` one.

> [!NOTE]
> Only the 5 last versions of each `-pre` package are kept in the package repository, every release is kept.

### Release (stable)
The release of the packages (channel `stable`) and the stable GitHub release are only triggered by a tag matching exactly `vx.x.x` (ex: `v1.0.0`), whose section must exist in the `CHANGELOG.md`.

> [!IMPORTANT]
> The version of a tag (`vx.x.x`, suffix ignored) must be the one of `project(... VERSION x.x.x)` in the `CMakeLists.txt`: the packages are refused otherwise.

### Downstream notification
`Dispatch (CI/CD)` has a commented `notify-downstream` job (`repository_dispatch` to another repository, like libutils -> docker-image), triggered after a package publication or by a commit containing `[release]`, once the unit tests passed.
