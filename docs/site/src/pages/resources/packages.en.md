+++
title = "Packages"
summary = "The xnote packages, their variants, the Windows packages and the pre-release channel."
section = "resources"
order = 1
keywords = "packages rpm deb arch pacman xnote-op xnote-db xnote-as pre release windows mingw64 gpg"
+++

## Packages {#packages}

The same packages exist as RPM (Fedora), DEB (Debian / Ubuntu) and Arch (pacman, `.pkg.tar.zst`): same names, content and dependencies. They are signed and published on the `gh-pages` branch ([install them](page:getting-started#packages)).

| Package | Content |
|---|---|
| `xnote` | installs the default package (`xnote-op`) |
| `xnote-op` | the executable compiled with the optimization options |
| `xnote-db` | the executable compiled with the debug options (debugging only) |
| `xnote-as` | the executable compiled with AddressSanitizer (debugging only) |

> [!WARNING]
> The three variants install the same `/usr/bin/xnote`: only one of them at a time.

## Both binaries {#payload}

Every package carries the binary of its system and the one of the other system, so the [install wizard](page:install-wizard#layout) can copy either one. Lookup order: the folder of the running binary (links resolved), then `<it>/../lib/xnote`, then `<it>/payload`.

| Package | Binary of the system | Binary of the other system |
|---|---|---|
| Linux (RPM, DEB, Arch) | `<libdir>/xnote/xnote` (`/usr/lib/xnote`, `/usr/lib64/xnote` on Fedora), with `/usr/bin/xnote` a link to it | `<libdir>/xnote/xnote.exe` |
| Windows (`mingw64-`) | `<dir>\xnote.exe` | `<dir>\payload\xnote` |

`WebView2Loader.dll` (BSD-3-Clause) sits beside `xnote.exe` in the Windows packages and in the Linux payload, and the wizard copies it next to the copied `xnote.exe`. Building the packages downloads the pinned `Microsoft.Web.WebView2` NuGet package at configure time (SHA-256 checked); `-DXNOTE_WEBVIEW2_LOADER=<path>` uses a local copy of the DLL.

With the static dependencies (`XNOTE_STATIC_DEPS`) the packages no longer require `openssl`; zlib is a system package only in that mode.

## Windows {#windows}

The same packages prefixed with `mingw64-` (`mingw64-xnote`...), cross compiled with MinGW-w64 and installed in the MinGW sysroot (`/usr/x86_64-w64-mingw32/sys-root/mingw` on Fedora, `/usr/x86_64-w64-mingw32` on Debian / Ubuntu). There is no `-as` variant: AddressSanitizer does not exist with MinGW.

## Pre-release {#pre}

Every package has a pre-release named `<package>-pre`, built from a tag `vX.Y.Z-<suffix>` or a commit containing `[build]`. A `-pre` package is obsoleted by any stable package of the same version or higher; only the 5 last versions of each `-pre` are kept in the repository.

## Downloads and links {#links}

| Link | Content |
|---|---|
| [Releases](https://github.com/TsukiNi22/xnote/releases) | the GitHub release of each stable tag, notes from the changelog, packages attached |
| [CHANGELOG.md](https://github.com/TsukiNi22/xnote/blob/main/CHANGELOG.md) | every version |
| [Project graph](graph.html) | files, classes, calls and tests of the repository |
