+++
title = "Getting started"
summary = "Install xnote from its packages or its sources, then run it."
section = "guide"
order = 1
keywords = "install setup dnf apt pacman packages first run build cmake help verbose"
+++

xnote is one binary, `xnote`: install it from the packages or build it from the sources.

> [!PLANNED]
> What xnote does is not defined yet: this version is the skeleton of the project (build, tests, packages, CI/CD and this site). The pages of its features come with them.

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

The variants of the packages are in [Packages](page:packages#packages).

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
xnote --help
xnote -v debug
```

| Flag | Effect |
|---|---|
| `-h`, `-help`, `--help` | displays the help and exits |
| `-v`, `--verbose <level>` | verbose level: `none`, `basic` (default), `advanced` or `debug` |
| `VERBOSE` (environment) | the same as `--verbose` |
