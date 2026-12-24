# Vendored third-party sources

Copied unchanged at a pinned version; each folder keeps its license. Each target is defined in `cmake/deps/<name>.cmake`.

| Name | Version | Files | License | Source archive (SHA-256) |
|---|---|---|---|---|
| `sqlite` | 3.54.1 | `sqlite3.c`, `sqlite3.h` | public domain | [sqlite-amalgamation-3540100.zip](https://sqlite.org/2026/sqlite-amalgamation-3540100.zip) (`0a9c8e34352dad46006aa82836d5383bff9dc6bc9ce5a60553c05aa30e6ad1f9`) |
| `yyjson` | 0.13.0 | `yyjson.c`, `yyjson.h` | MIT | [yyjson 0.13.0](https://github.com/ibireme/yyjson/archive/refs/tags/0.13.0.tar.gz) (`34e0f62a2bc11ab20d601e8ca1cc2b2079503aa45119a19133d89d19b94a0fae`) |
| `httplib` | 0.69.0 | `httplib.h`, `httplib.cc` | MIT | [cpp-httplib v0.69.0](https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.69.0.tar.gz) (`b3c60c5bc4c86dfa5b84281229d31c5ac975bc1b99707104fa912f9982e342f1`) |
| `blake3` | 1.8.9 | `c/blake3{,_dispatch,_portable}.c`, `blake3{,_impl}.h` (portable C) | CC0-1.0 or Apache-2.0 | [BLAKE3 1.8.9](https://github.com/BLAKE3-team/BLAKE3/archive/refs/tags/1.8.9.tar.gz) (`e5c4e4cc0cf38530aa34ed9db3579e0bcfb8a130029f724196a7e8ec9be69748`) |
| `bcrypt_pbkdf` | OpenSSH V_10_6_P2 | `openbsd-compat/bcrypt_pbkdf.c`, `blowfish.c`, `blf.h` | ISC, BSD-3-Clause | [openssh-portable V_10_6_P2](https://github.com/openssh/openssh-portable/archive/refs/tags/V_10_6_P2.tar.gz) (`c93873149687f9c80226dced4a4588ad7d0ad1bcd0b3220b0bb155ac836e8719`) |
| `pugixml` | 1.16 | `src/pugixml.{cpp,hpp}`, `pugiconfig.hpp` | MIT | [pugixml 1.16](https://github.com/zeux/pugixml/releases/download/v1.16/pugixml-1.16.tar.gz) (`4cee1ca4aad395170f4c7a07824f3bdd41f28316c6e1e1090a1425b278ec0b4b`) |
| `md4c` | 0.6.0 | `src/md4c{,-html}.{c,h}`, `entity.{c,h}` | MIT | [md4c 0.6.0](https://github.com/mity/md4c/archive/refs/tags/v0.6.0.tar.gz) (`4d151298125a81da3b2efa2e0eed8bdb7a9318569804e4fa4d7a2375ab83ef70`) |
| `monocypher` | 4.0.3 | `src/monocypher.{c,h}` | CC0-1.0 or BSD-2-Clause | [monocypher 4.0.3](https://github.com/LoupVaillant/Monocypher/releases/download/4.0.3/monocypher-4.0.3.tar.gz) (`8cc9bc341a66249016db9bd70e9142d8d0aef9945973744b1ac05dbc55d8ee66`) |
| `qrcodegen` | 1.8.0 | `cpp/qrcodegen.{cpp,hpp}` | MIT (in the files) | [QR-Code-generator v1.8.0](https://api.github.com/repos/nayuki/QR-Code-generator/tarball/v1.8.0) (`3354823daa29045f05062280f1c2e16461c9de9e26fb3ea35c210ce3cf9639d2`) |

- `bcrypt_pbkdf`: `includes.h`, `crypto_api.h` and `bcrypt_pbkdf.h` next to the copies are xnote's (the portability
  layer OpenSSH gives them), not upstream.
- SQLite: the SHA3-256 of the archive matches the one published on <https://sqlite.org/download.html>.
- cpp-httplib: `httplib.h` and `httplib.cc` are the output of its `split.py` (one compiled copy instead of the
  whole header in each file that includes it).

## Update one
```bash
# 1. download the new archive into an empty temporary folder, check its hash
# 2. copy the files listed above over the old ones (httplib: python3 -I <src>/split.py -o <tmp>)
# 3. update this table and the version strings checked by tests/xnote/core/ThirdParty.cpp
```
