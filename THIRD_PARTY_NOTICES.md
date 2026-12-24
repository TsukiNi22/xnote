# Third-party notices

The MIT license of `xnote` ([LICENSE](LICENSE)) covers the code of `xnote` itself. The components below keep their own
license; `xnote --licenses` lists the ones linked into the binary.

| Component | Version | License | How it is used |
| --------- | ------- | ------- | -------------- |
| [libutils](https://github.com/TsukiNi22/libutils) | >= 5.0.0 | MIT | static library |
| [libx](https://github.com/TsukiNi22/libx) | >= 0.7.0 | MIT | static library |
| mingw-w64 runtime and winpthreads (Windows) | Fedora image | see `licenses/` of the Windows zip | statically linked in `xnote.exe` |
| c2dmp (`utils::algorithms::c2dmp`, in libutils) | with libutils | MIT **for xnote only** (see below) | fuzzy search, text tools |
| [OpenSSL](https://www.openssl.org) | 3.5.10 | Apache-2.0 | statically linked in the release packages (system library in dev builds) |
| [zlib](https://zlib.net) | 1.4 | Zlib | statically linked (superbuild) |
| [SQLite](https://sqlite.org) | 3.54.1 | public domain | compiled in (`third_party/sqlite`) |
| [yyjson](https://github.com/ibireme/yyjson) | 0.13.0 | MIT | compiled in (`third_party/yyjson`) |
| [cpp-httplib](https://github.com/yhirose/cpp-httplib) | 0.69.0 | MIT | compiled in (`third_party/httplib`) |
| [BLAKE3](https://github.com/BLAKE3-team/BLAKE3) | 1.8.9 | CC0-1.0 or Apache-2.0 | compiled in (`third_party/blake3`) |
| `bcrypt_pbkdf.c`, `blowfish.c` ([OpenSSH portable](https://github.com/openssh/openssh-portable)) | V_10_6_P2 | ISC, BSD-3-Clause | compiled in (`third_party/bcrypt_pbkdf`) |
| [pugixml](https://pugixml.org) | 1.16 | MIT | compiled in (`third_party/pugixml`) |
| [md4c](https://github.com/mity/md4c) | 0.6.0 | MIT | compiled in (`third_party/md4c`) |
| [Monocypher](https://monocypher.org) | 4.0.3 | CC0-1.0 or BSD-2-Clause | compiled in (`third_party/monocypher`) |
| [QR Code generator](https://github.com/nayuki/QR-Code-generator) (nayuki) | 1.8.0 | MIT | compiled in (`third_party/qrcodegen`) |
| [libarchive](https://libarchive.org) | 3.8.12 | BSD-2-Clause | statically linked (superbuild) |
| [XZ Utils](https://tukaani.org/xz/) (`liblzma`) | 5.8.5 | 0BSD | statically linked (superbuild) |
| [zstd](https://github.com/facebook/zstd) | 1.6.0 | BSD-3-Clause | statically linked (superbuild) |
| [libharu](https://github.com/libharu/libharu) | 2.4.6 | Zlib/libpng | statically linked (superbuild) |
| [curl](https://curl.se) (`libcurl`) | 8.24.0 | curl license | statically linked (superbuild) |
| [lexbor](https://github.com/lexbor/lexbor) | 3.0.0 | Apache-2.0 | statically linked (superbuild) |
| [Tor](https://www.torproject.org) (`libtor`) | 0.4.9.18 | BSD-3-Clause | statically linked (superbuild, `XNOTE_WITH_TOR`) |
| [libevent](https://libevent.org) | 2.1.12-stable | BSD-3-Clause | statically linked (superbuild, `XNOTE_WITH_TOR`) |
| [noble-curves](https://github.com/paulmillr/noble-curves), [noble-ciphers](https://github.com/paulmillr/noble-ciphers) | 1.9.7, 1.3.0 | MIT | vendored in `web/vendor/noble` (server mode page) |
| [WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2) (header `WebView2.h`) | 1.0.4314.35 | BSD-3-Clause | header only, Windows window (`third_party/webview2`) |
| `WebView2Loader.dll` (same NuGet package, `runtimes/win-x64/native/`) | 1.0.4314.35 | BSD-3-Clause | binary shipped beside `xnote.exe` in the Windows packages and in the Linux payload (the wizard copies it next to the copied `xnote.exe`); the NuGet file is pinned by SHA-256 `90778deb1b77e36292828b4b5833c9255c27533f40e0ddd55891ae718944edc4` |
| [PDF.js](https://github.com/mozilla/pdf.js) (`pdfjs-dist`) | 6.5.438 | Apache-2.0 | vendored in `web/vendor/pdfjs` (PDF viewer, worker and standard fonts), served from the app's own origin |
| PDF.js standard fonts: Foxit (`*.pfb`), Liberation Sans (`*.ttf`) | with PDF.js 6.5.438 | Foxit license, Liberation license (GPLv2 with the font exception), texts in `web/vendor/pdfjs/standard_fonts/` | fallback fonts of the PDF viewer, served as data files, never linked into the binary |
| [three.js](https://threejs.org) | 0.187.0 | MIT | vendored in `web/vendor/three` (core, glTF / OBJ / STL loaders, orbit controls), served from the app's own origin |

## c2dmp

Copyright (c) 2026 Tsukini.

c2dmp, from libutils, is licensed to xnote under the MIT license by its author, for use within xnote only.
This grant does not extend to any other project or use.
Outside xnote, c2dmp stays under the Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License
(CC BY-NC-SA 4.0): <https://creativecommons.org/licenses/by-nc-sa/4.0/>.

## libutils

Copyright (c) 2026 Tsukini. MIT license: <https://github.com/TsukiNi22/libutils/blob/main/LICENSE>.

## OpenSSL

Copyright (c) 1998-2026 The OpenSSL Project Authors.
Copyright (c) 1995-1998 Eric A. Young, Tim J. Hudson.
Apache License 2.0: <https://www.openssl.org/source/license.html>.

## zlib

Copyright (C) 1995-2026 Jean-loup Gailly and Mark Adler. zlib license: <https://zlib.net/zlib_license.html>.

## SQLite

The SQLite source code is in the public domain: <https://sqlite.org/copyright.html>.

## yyjson

Copyright (c) 2020 YaoYuan <ibireme@gmail.com>. MIT license, text below.

## cpp-httplib

Copyright (c) 2017 yhirose. MIT license, text below.

## WebView2 SDK

Copyright (C) Microsoft Corporation. All rights reserved. BSD 3-Clause license, text below. The unmodified header
`WebView2.h` of the NuGet package `Microsoft.Web.WebView2` 1.0.4314.35 is vendored (`third_party/webview2/`), and its
`WebView2Loader.dll` is shipped beside `xnote.exe`; the WebView2 runtime itself is a Windows component and is not part of xnote.

```text
Copyright (C) Microsoft Corporation. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

   * Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.
   * Redistributions in binary form must reproduce the above
copyright notice, this list of conditions and the following disclaimer
in the documentation and/or other materials provided with the
distribution.
   * The name of Microsoft Corporation, or the names of its contributors 
may not be used to endorse or promote products derived from this
software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## PDF.js

Copyright Mozilla Foundation and the PDF.js contributors. Apache License 2.0, full text in `web/vendor/pdfjs/LICENSE`. The files `pdf.min.mjs` and `pdf.worker.min.mjs` of `pdfjs-dist` 6.5.438 are vendored unchanged, with the 16 files of `standard_fonts` and their two license texts (`LICENSE_FOXIT`, `LICENSE_LIBERATION`). The fonts are fallbacks for PDF files that do not embed theirs. Source and SHA-256 of every file: `web/vendor/README.md`.

## three.js

Copyright (c) 2010-2026 three.js authors. MIT license, text in `web/vendor/three/LICENSE` and below. `three.module.js`, `three.core.js` and the `examples/jsm` files (glTF, OBJ and STL loaders, orbit controls, two utils) of `three` 0.187.0 are vendored; the only change is the specifier `from 'three';` rewritten to a relative path (`web/vendor/README.md`).

## BLAKE3

Dual licensed CC0-1.0 or Apache-2.0, taken under CC0-1.0 (`third_party/blake3/LICENSE_CC0`, `LICENSE_A2`).

## bcrypt_pbkdf and Blowfish (OpenSSH portable)

```text
Copyright (c) 2013 Ted Unangst <tedu@openbsd.org>

Permission to use, copy, modify, and distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

Blowfish block cipher for OpenBSD
Copyright 1997 Niels Provos <provos@physnet.uni-hamburg.de>
All rights reserved.

Implementation advice by David Mazieres <dm@lcs.mit.edu>.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.
3. The name of the author may not be used to endorse or promote products
   derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## Libraries of the import, export, network and server features

- pugixml: Copyright (c) 2006-2026 Arseny Kapoulkine. MIT license, text below.
- md4c: Copyright (c) 2016-2026 Martin Mitas. MIT license, text below.
- QR Code generator: Copyright (c) Project Nayuki. MIT license, text below.
- noble-curves, noble-ciphers: Copyright (c) 2022 Paul Miller (<https://paulmillr.com>). MIT license, text below and in
  `web/vendor/noble`.
- Monocypher: Copyright (c) 2017-2023 Loup Vaillant and contributors. BSD-2-Clause license, text below (also offered
  under CC0-1.0).
- libarchive: Copyright (c) 2003-2026 Tim Kientzle and contributors. BSD-2-Clause license, text below.
- zstd: Copyright (c) Meta Platforms, Inc. and affiliates. BSD-3-Clause license, text below.
- Tor: Copyright (c) 2001-2004 Roger Dingledine, 2004-2006 Roger Dingledine and Nick Mathewson, 2007-2026 The Tor
  Project, Inc. BSD-3-Clause license, text below. Tor is a trademark of The Tor Project, Inc.; xnote is not endorsed
  by it.
- libevent: Copyright (c) 2000-2007 Niels Provos, 2007-2012 Niels Provos and Nick Mathewson. BSD-3-Clause license,
  text below.
- XZ Utils (`liblzma`): 0BSD, no notice required.
- libharu: Copyright (c) 1999-2006 Takeshi Kanno, 2007-2026 Antony Dovgal and contributors. Zlib/libpng license:
  <https://github.com/libharu/libharu/blob/master/LICENSE>.
- lexbor: Copyright (c) 2018-2026 Alexander Borisov. Apache License 2.0: <https://www.apache.org/licenses/LICENSE-2.0>.

## curl

```text
Copyright (c) 1996 - 2026, Daniel Stenberg, <daniel@haxx.se>, and many
contributors, see the THANKS file.

All rights reserved.

Permission to use, copy, modify, and distribute this software for any purpose
with or without fee is hereby granted, provided that the above copyright notice
and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF THIRD PARTY RIGHTS. IN
NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE
OR OTHER DEALINGS IN THE SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall not
be used in advertising or otherwise to promote the sale, use or other dealings
in this Software without prior written authorization of the copyright holder.
```

## BSD license texts (Monocypher, libarchive: 2 clauses; zstd, Tor, libevent: 3 clauses)

```text
Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.
3. (3-clause license only) Neither the name of the copyright holder nor the
   names of its contributors may be used to endorse or promote products derived
   from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## MIT license text (libutils, yyjson, cpp-httplib, three.js, pugixml, md4c, QR, noble)

```text
Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
