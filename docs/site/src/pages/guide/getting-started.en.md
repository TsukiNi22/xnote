+++
title = "Getting started"
summary = "Install xnote from its packages or its sources, then run it."
section = "guide"
order = 1
keywords = "install setup dnf apt pacman packages first run build cmake help verbose"
+++

xnote is one binary, `xnote`: install it from the packages or build it from the sources.

## Install from the packages {#packages}

The packages are RPM (Fedora), DEB (Debian / Ubuntu) and Arch (pacman), signed with the key `RPM-GPG-KEY-tsukini` and published on the `gh-pages` branch. The `setup.sh` of the repository registers that package repository and its key in the package manager of the system:

```bash "Terminal"
curl -fsSL https://raw.githubusercontent.com/TsukiNi22/xnote/main/setup.sh | bash -s
sudo dnf install xnote          # or: sudo apt install xnote / sudo pacman -S xnote
```

| Argument | Effect |
|---|---|
| `--install` | also installs the package (by default only the repository and the key) |
| `--pre` | selects the pre-release package `xnote-pre` |
| `--windows` | selects the Windows packages `mingw64-xnote` (rpm / deb only) |
| `--no-sudo` | runs without `sudo` (the script must already run as root) |

Every package carries both the Linux and the Windows binary for the wizard. The variants of the packages are in [Packages](page:packages#packages).

## Windows {#windows}

x86_64, Windows 10 1903 or later, from the files of a release:

| File | Use |
|---|---|
| `xnote-windows-x64-setup.exe` | installer (administrator): `Program Files\xnote`, Start menu, *Add or remove programs*; `/S` for a silent run |
| `xnote-windows-x64.zip` | portable: unzip and run `xnote.exe`; `install.ps1 -Name xnote` installs it for one user (`-Uninstall` removes it) |

The files are not signed: SmartScreen says *Windows protected your PC*. *More info*, then *Run anyway*. An uninstall keeps the bases, settings and tools (`%LOCALAPPDATA%\xnote`). The window needs the WebView2 runtime (part of Windows 11), else Edge `--app`, else the browser.

| Different on Windows | Behaviour |
|---|---|
| sensitive base in an Edge / Chromium `--app` window | refused with a message: WebView2 or `--tty` |
| OSINT tools run by xnote | they run in the current and temp folders of xnote, not in a private one |

## Build from the sources {#sources}

| Needs | Version |
|---|---|
| `clang++` / `cmake` | C++20 / `>= 3.20` |
| `python3` | `>= 3.8` |
| [libutils](https://github.com/TsukiNi22/libutils) | `5.x` (`>= 5.0.0`) |

```bash "Terminal"
git clone https://github.com/TsukiNi22/xnote.git
cd xnote
cmake -S . -B build -DCMAKE_BUILD_TYPE=Optimized
cmake --build build --parallel $(nproc)                       # ./xnote at the root
sudo cmake --build build --target install --parallel $(nproc) # /usr/local/bin/xnote
```

The Windows build is in [Development](page:development#windows).

## First run {#run}

```bash "Terminal"
xnote --demo
```

xnote starts its [local server](page:local-server#listen), opens the UI in [its window](page:window#backends) (the default browser only for a plain base) and stops when the window closes, on Ctrl+C or on SIGTERM. `--demo` opens a generated base of fake data: nothing is written to your own bases.

| Command | Effect |
|---|---|
| `xnote <folder>` | the app: opens a base folder; a missing or empty folder becomes a new Notebook base named after it, a folder holding other files is refused (`storage.base_not_found`) |
| `xnote` | the app: the [main app](page:roles#main) with the [install wizard](page:install-wizard#steps) when no base is around, else the picker of the [install folder](page:bases-and-levels#folder) |
| `xnote --demo` | the app on a temporary Notebook base of fake data, deleted at exit (not with a folder) |
| `xnote <folder> --no-window` | prints the launch address instead of opening a window |
| `xnote --tty` | the [terminal UI](page:terminal-ui#screens) |
| `xnote serve <folder>` | the local server only, no window |
| `xnote --web-dir <folder>` | serves the UI from a folder at each request (development) |
| `xnote --version`, `--licenses` | the version; the third-party code and its licenses |

| Flag | Effect |
|---|---|
| `-p`, `--port <port>` | port of the server, `0` (default) picks a random one |
| `--window <backend>` | `auto` (default), `webview`, `app`, `browser` or `none` |
| `--tty` | terminal UI |
| `--bases-dir <folder>` | the install folder where the picker looks for bases and creates new ones |
| `--heartbeat-ttl <s>` | seconds without a page heartbeat before a sensitive base is wiped, 2 to 600, `20` by default |
| `-v`, `--verbose <level>` | `none`, `basic` (default), `advanced` or `debug` |
| `-h`, `--help` | displays the help and exits |

> [!WARNING]
> The launch address holds a ticket that works once, for 30 seconds. Open it on the same machine; a second use is refused.

> [!NOTE]
> Without a folder and without `--demo`, xnote starts on the bases picker: create a base, unlock or open one. `xnote <encrypted folder>` adds that folder to the picker wherever it is, selects the base and asks its passphrase. Ctrl+C and SIGTERM stop xnote cleanly (exit 0).

> [!NOTE]
> The Notebook works end to end. The Profiler and Vault screens show demo data until their milestones ([roadmap](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ROADMAP.md)).
