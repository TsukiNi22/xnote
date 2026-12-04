# Vendored third-party sources

Copied unchanged at a pinned version; each folder keeps its license. Each target is defined in `cmake/deps/<name>.cmake`.

| Name | Version | Files | License | Source archive (SHA-256) |
|---|---|---|---|---|
| `sqlite` | 3.54.1 | `sqlite3.c`, `sqlite3.h` | public domain | [sqlite-amalgamation-3540100.zip](https://sqlite.org/2026/sqlite-amalgamation-3540100.zip) (`0a9c8e34352dad46006aa82836d5383bff9dc6bc9ce5a60553c05aa30e6ad1f9`) |
| `yyjson` | 0.13.0 | `yyjson.c`, `yyjson.h` | MIT | [yyjson 0.13.0](https://github.com/ibireme/yyjson/archive/refs/tags/0.13.0.tar.gz) (`34e0f62a2bc11ab20d601e8ca1cc2b2079503aa45119a19133d89d19b94a0fae`) |
| `httplib` | 0.69.0 | `httplib.h`, `httplib.cc` | MIT | [cpp-httplib v0.69.0](https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.69.0.tar.gz) (`b3c60c5bc4c86dfa5b84281229d31c5ac975bc1b99707104fa912f9982e342f1`) |

- SQLite: the SHA3-256 of the archive matches the one published on <https://sqlite.org/download.html>.
- cpp-httplib: `httplib.h` and `httplib.cc` are the output of its `split.py` (one compiled copy instead of the
  whole header in each file that includes it).

## Update one
```bash
# 1. download the new archive into an empty temporary folder, check its hash
# 2. copy the files listed above over the old ones (httplib: python3 -I <src>/split.py -o <tmp>)
# 3. update this table and the version strings checked by tests/xnote/core/ThirdParty.cpp
```
