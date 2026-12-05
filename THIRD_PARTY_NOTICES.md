# Third-party notices

The MIT license of `xnote` ([LICENSE](LICENSE)) covers the code of `xnote` itself. The components below keep their own
license; `xnote --licenses` lists the ones linked into the binary.

| Component | Version | License | How it is used |
| --------- | ------- | ------- | -------------- |
| [libutils](https://github.com/TsukiNi22/libutils) | >= 5.0.0 | MIT | static library |
| c2dmp (`utils::algorithms::c2dmp`, in libutils) | with libutils | MIT **for xnote only** (see below) | fuzzy search, text tools |
| [OpenSSL](https://www.openssl.org) | 3.5.10 | Apache-2.0 | statically linked in the release packages (system library in dev builds) |
| [zlib](https://zlib.net) | 1.4 | Zlib | statically linked (superbuild) |
| [SQLite](https://sqlite.org) | 3.54.1 | public domain | compiled in (`third_party/sqlite`) |
| [yyjson](https://github.com/ibireme/yyjson) | 0.13.0 | MIT | compiled in (`third_party/yyjson`) |
| [cpp-httplib](https://github.com/yhirose/cpp-httplib) | 0.69.0 | MIT | compiled in (`third_party/httplib`) |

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

## MIT license text (libutils, yyjson, cpp-httplib)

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
