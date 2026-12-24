# Third-party dependencies

Everything xnote links or embeds: how it is built static for Linux and MinGW-w64, and its license against the
[MIT LICENSE](../../LICENSE). libutils comes first: a need it covers takes no new dependency.
Architecture: [ARCHITECTURE.md](ARCHITECTURE.md).

## 1. What libutils 5 already gives
| Need | libutils | Note |
|---|---|---|
| CLI, settings | `utils::arguments::ArgParser`, `Settings` | roles, `serve`, `--tty`, `--web-dir` |
| errors | `utils::exception` + generated codes | one JSON per module in `cmake/config/exceptions/` |
| fuzzy search | `utils::algorithms::c2dmp` | the c2dmp tier of the search (threshold 0.3) |
| child processes | `utils::encapsulation::Process`, `Pipe`, `Poll` | Tor child, OSINT runner, Chromium fallback |
| `dlopen` | `utils::encapsulation::SharedObject` | WebKitGTK backend |
| timers, workers | `utils::system::Scheduler`, `LoadBalancer`, `IdHandler` | idle lock, jobs, ids |
| platform calls | `utils::platform::` | same code on Linux and Windows |
| terminal | `utils::iomanip`, `utils::cli` | `--tty` (ANSI, mouse, keys) |
| base64 | `utils::smanip::codec::Base64Codec` | API payloads, exports |
| AES-256-GCM | `utils::security::encryption::AESKey` | not for secrets: it works on `std::string` (copies) |

Not in libutils, so taken from outside: HTTP, JSON, SQLite, KDF, archives, XML, HTML parsing, Tor, webview.
OpenSSL, required by libutils, serves every primitive of xnote.

## 2. Dependencies
Versions are minimums. Each task that vendors one pins the exact release and its SHA-256 in `cmake/deps/<name>.cmake`.

| Name | Used for | License | Version | Kind |
|---|---|---|---|---|
| [SQLite](https://sqlite.org) amalgamation | bases, FTS5 search, in-memory sealed bases | public domain | >= 3.50 | vendored |
| [cpp-httplib](https://github.com/yhirose/cpp-httplib) | HTTP/1.1 server, SSE | MIT | >= 0.20 | vendored header |
| [yyjson](https://github.com/ibireme/yyjson) | JSON (custom zeroing allocator) | MIT | >= 0.10 | vendored |
| [OpenSSL](https://openssl.org) | AES-GCM, Argon2id, HKDF, hashes, keys, TLS of libcurl | Apache-2.0 | 3.5 LTS (3.5.10) | superbuild |
| [Monocypher](https://monocypher.org) | X25519 + Elligator 2 (CPace), XChaCha20-Poly1305 | BSD-2-Clause or CC0 | >= 4.0.2 | vendored |
| [BLAKE3](https://github.com/BLAKE3-team/BLAKE3) C | vault hash tab | CC0 or Apache-2.0 | >= 1.5 | vendored (portable C) |
| `bcrypt_pbkdf.c`, `blowfish.c` (OpenSSH portable) | passphrase of OpenSSH private keys | ISC, BSD-3-Clause | OpenSSH >= 9.0 | vendored |
| WebView2 SDK header (`third_party/webview2`) | WebView2 window on Windows, COM API called directly (no `webview` library: it fixes the data folder in `%APPDATA%`, has no InPrivate and no navigation hook) | BSD-3-Clause (Microsoft) | 1.0.4314.35 | vendored header |
| [zlib](https://zlib.net) | gzip of assets, archives | Zlib | >= 1.3.1 (1.4) | superbuild |
| [zstd](https://github.com/facebook/zstd) | `tar.zst` | BSD-3-Clause (dual GPL-2.0, BSD taken) | >= 1.5.6 | superbuild |
| [xz / liblzma](https://tukaani.org/xz/) | 7z (LZMA2) | 0BSD (5.6+) | >= 5.6.3 | superbuild |
| [libarchive](https://libarchive.org) | zip (with AES-256), tar.gz, tar.zst, 7z without password | BSD-2-Clause | >= 3.7.7 | superbuild |
| [libcurl](https://curl.se) | link checks, previews, Internet Archive, web search (SOCKS5h) | curl (MIT-style) | >= 8.10 | superbuild |
| [tor](https://torproject.org) (`libtor.a`, `tor_api.h`) | embedded Tor, the default route | BSD-3-Clause (+ bundled permissive) | 0.4.9.x (0.4.9.18) | superbuild |
| [libevent](https://libevent.org) | required by tor | BSD-3-Clause | 2.1.12 | superbuild |
| [lexbor](https://github.com/lexbor/lexbor) | HTML parse for reader view and tracker filter | Apache-2.0 | >= 2.4 | superbuild |
| [pugixml](https://pugixml.org) | KeePass `.kdbx` XML, GraphML, GEXF | MIT | >= 1.14 | vendored |
| [md4c](https://github.com/mity/md4c) | Markdown to HTML (exports) | MIT | >= 0.5.2 | vendored |
| [libharu](https://github.com/libharu/libharu) | PDF export | Zlib/libpng | >= 2.4.4 | superbuild |
| [QR Code generator](https://github.com/nayuki/QR-Code-generator) C++ | pairing code for phones | MIT | >= 1.8.0 | vendored |
| [GoogleTest](https://github.com/google/googletest) | unit tests only | BSD-3-Clause | >= 1.15 | system / FetchContent |

Embedded in `web/` (served by the binary):

| Name | Used for | License | Version |
|---|---|---|---|
| [PDF.js](https://mozilla.github.io/pdf.js/) | PDF viewer | Apache-2.0 | >= 4.10 |
| [three.js](https://threejs.org) | glTF / OBJ / STL viewer and 3D nodes | MIT | >= r170 |
| [noble-curves](https://github.com/paulmillr/noble-curves), [noble-ciphers](https://github.com/paulmillr/noble-ciphers) | CPace and XChaCha20-Poly1305 in the page (server mode) | MIT | >= 1.8, >= 1.2 |

Found at run time and never shipped: WebKitGTK and GTK (LGPL-2.1, by `dlopen`), the WebView2 runtime, Chromium-like
browsers, the OSINT tools. Loading a system library at run time adds no license duty to xnote.

## 3. How each one is built
- **vendored**: the release sources sit in `third_party/<name>/` with their license. A `cmake/deps/<name>.cmake`
  builds them as a `STATIC` library inside the main build, Linux and MinGW alike.
- **superbuild**: `cmake/deps/superbuild/` (ExternalProject) downloads the pinned tarball and checks its SHA-256
  (`versions.cmake`). It installs static libraries into `XNOTE_DEPS_PREFIX`, by default
  `~/.cache/xnote-deps/<triplet>` (`x86_64-linux-gnu`, `x86_64-w64-mingw32`); the tarballs stay in
  `~/.cache/xnote-deps/downloads`. Only `scripts/deps.sh [linux|mingw|all]` runs it: the app configure never downloads.
- `scripts/deps.sh` is idempotent: `<prefix>/xnote-deps.stamp` holds the hash of the superbuild files
  (`cmake -P cmake/deps/superbuild/prefix.cmake` prints it); a prefix with another stamp is deleted and built again.
  One run at a time (`flock`), `nice -n 19`, `XNOTE_DEPS_JOBS` jobs (2 by default). Logs on stderr, prefixes on stdout.
- The prefix is built once and shared by every session; CI caches it under the same key.
- `-DXNOTE_STATIC_DEPS=ON` (`cmake/deps/superbuild/use.cmake`) builds against the prefix; `OFF`, the default, keeps the
  system `-devel` packages (quick local builds, tests). Release packages use `ON`. A prefix missing or out of date
  stops the configure with the command to run.

- `WebView2Loader.dll` (BSD-3-Clause) goes beside `xnote.exe` in the Windows packages and in the Linux payload
  (`cmake/package/webview2_loader.cmake`). The configure downloads the pinned NuGet package `Microsoft.Web.WebView2`
  1.0.4314.35 (network) and checks its SHA-256 (`90778deb...944edc4`); `-DXNOTE_WEBVIEW2_LOADER=<path>` uses a local copy
  of the DLL instead, with no download.
- zlib, libarchive, liblzma, zstd and libharu are needed by every build (import / export): without
  `XNOTE_STATIC_DEPS`, the system `zlib-devel`, `libarchive-devel` (>= 3.7.7), `xz-devel` (>= 5.6) and `libharu-devel`.

| Pinned | Version | SHA-256 of the tarball |
|---|---|---|
| zlib | 1.4 | `02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584` |
| OpenSSL | 3.5.10 | `809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03` |
| zstd | 1.6.0 | `2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8` |
| xz (liblzma) | 5.8.5 | `7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789` |
| libarchive | 3.8.12 | `eee4c0cd98fd69ca77fa1d8aaca8fc5ecbb93551f3f577ab4fa81cee86faa950` |
| libharu | 2.4.6 | `ec8f327520d1d354ce58b5d2af75b64f380cddc522437c169463b39760921348` |

| Superbuild | Linux | MinGW-w64 |
|---|---|---|
| OpenSSL | `./Configure linux-x86_64 -fPIC` + the options below | `./Configure mingw64 --cross-compile-prefix=x86_64-w64-mingw32-` + the same |
| zlib, zstd, xz | CMake `-DBUILD_SHARED_LIBS=OFF` | same with the toolchain file |
| libarchive | CMake, `ENABLE_OPENSSL ON`, ACL, xattr, iconv, bzip2, lz4 off | same, `ENABLE_CNG OFF` (OpenSSL for zip AES) |
| libcurl | CMake, OpenSSL, HTTP(S) only, SOCKS on, `CURL_STATICLIB` | same |
| libevent | CMake `EVENT__LIBRARY_TYPE=STATIC`, OpenSSL off | same |
| tor | `./configure --enable-static-openssl --enable-static-libevent --enable-static-zlib --disable-asciidoc`, keep `libtor.a` | `--host=x86_64-w64-mingw32`, as tor-browser-build does |
| lexbor | CMake `LEXBOR_BUILD_SHARED=OFF` | same |
| libharu | CMake `BUILD_SHARED_LIBS=OFF`, PNG off, zlib from the prefix | same |

- OpenSSL options: `no-shared no-apps no-docs no-tests no-legacy no-module no-dso no-autoload-config no-zlib`: static
  libraries only, no loadable provider or engine, and no `openssl.cnf` read at start (a config file never changes the
  crypto of the app). The default `OPENSSLDIR` is kept for the CA store of libcurl, set by its task.
- libutils links OpenSSL: it is a static archive whose CMake config calls `find_dependency(OpenSSL)` and links
  `OpenSSL::SSL` and `OpenSSL::Crypto`, so the final link takes the OpenSSL found first. `use.cmake` sets
  `OPENSSL_ROOT_DIR=<prefix>` and `OPENSSL_USE_STATIC_LIBS=ON` (MinGW: the prefix added to `CMAKE_FIND_ROOT_PATH`)
  before `find_package(utils)`, so the static OpenSSL wins; `openssl.cmake` stops when `OpenSSL::Crypto` is not the
  one of the prefix. No libutils rebuild: OpenSSL keeps its ABI inside major 3 (libutils for MinGW is built on the
  3.2 headers of `mingw64-openssl`, linked here with 3.5).
- Windows extra system libraries: `ws2_32 crypt32` (FindOpenSSL), `bcrypt` (`openssl.cmake`), later `iphlpapi ole32
  shlwapi version user32 advapi32 shell32` for the other deps.
- Once static, the `mingw64-openssl` package requirement of `xnote` (root `CMakeLists.txt`, CPack) is removed.
- CI: `static-deps.yml` builds the prefix in `ghcr.io/tsukini22/ci-web` (Linux) and `mingw64-ci-web` (MinGW), on a push changing the
  superbuild (or by hand). It runs only when the repository variable `CI_WEB_READY` is `true` (the image is published).
- Its cache key is `xnote-deps-<triplet>-<image>-<hash of cmake/deps/superbuild/**, scripts/deps.sh, the MinGW toolchain>`.
- `build-packages.yml` restores that cache and configures with `XNOTE_STATIC_DEPS=ON` when `CI_WEB_READY` is `true`
  (a missing cache fails the job); the unit test jobs keep the system packages.
- The superbuild needs `perl` with `IPC::Cmd`, `Time::Piece` and `FindBin` (Fedora: `perl-IPC-Cmd perl-Time-Piece
  perl-FindBin`), `make`, `clang` and MinGW-w64 gcc.

## 4. License check
- Every dependency above is permissive (public domain, MIT, BSD, ISC, Zlib, curl, 0BSD, CC0, Apache-2.0): all can
  ship inside the MIT program.
- Duties: keep each license text and list them in `THIRD_PARTY_NOTICES.md`, shipped in the packages and shown by
  `xnote --licenses`. Apache-2.0 parts (OpenSSL, lexbor, PDF.js) also keep any NOTICE file.
- No copyleft code is linked: the GPL option of zstd is not taken, WebKitGTK is only loaded at run time.

> [!NOTE]
> c2dmp (the `algorithms` section of libutils, CC BY-NC-SA 4.0) is licensed to `xnote` under MIT by its author, for use
> within `xnote` only. The packages stay `MIT`; the grant is written in `THIRD_PARTY_NOTICES.md`, installed with the binary.

Not used on purpose:
- 7-Zip code (LGPL parts): encrypted 7z comes from xnote's own `transfer::SevenZip`, written from the public 7z format
  notes, on liblzma and OpenSSL;
- SQLCipher: the sealed envelope keeps every decrypted byte in RAM instead;
- EasyList inside the binary (GPL-3.0 / CC BY-SA): a user can load a list at run time.
