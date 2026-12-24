# Pinned sources of the static deps superbuild (docs/dev/DEPENDENCIES.md): a version change is a new hash here
# SHA-256 checked against the files published by each project (openssl-*.tar.gz.sha256, zlib.net)

# zlib (Zlib license): gzip of the assets, archives
set(XNOTE_ZLIB_VERSION 1.4)
set(XNOTE_ZLIB_URL "https://github.com/madler/zlib/releases/download/v${XNOTE_ZLIB_VERSION}/zlib-${XNOTE_ZLIB_VERSION}.tar.gz")
set(XNOTE_ZLIB_SHA256 02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584)

# OpenSSL 3.5 LTS (Apache-2.0): every primitive of xnote and of libutils
set(XNOTE_OPENSSL_VERSION 3.5.10)
set(XNOTE_OPENSSL_URL "https://github.com/openssl/openssl/releases/download/openssl-${XNOTE_OPENSSL_VERSION}/openssl-${XNOTE_OPENSSL_VERSION}.tar.gz")
set(XNOTE_OPENSSL_SHA256 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03)

# zstd (BSD-3-Clause): tar.zst containers
set(XNOTE_ZSTD_VERSION 1.6.0)
set(XNOTE_ZSTD_URL "https://github.com/facebook/zstd/releases/download/v${XNOTE_ZSTD_VERSION}/zstd-${XNOTE_ZSTD_VERSION}.tar.gz")
set(XNOTE_ZSTD_SHA256 2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8)

# xz / liblzma (0BSD): LZMA2 of the 7z containers
set(XNOTE_XZ_VERSION 5.8.5)
set(XNOTE_XZ_URL "https://github.com/tukaani-project/xz/releases/download/v${XNOTE_XZ_VERSION}/xz-${XNOTE_XZ_VERSION}.tar.gz")
set(XNOTE_XZ_SHA256 7393bd41ebac79c9817547f27b599a55db5574978f5902453f5a9e6665fec789)

# libarchive (BSD-2-Clause): zip, 7z and tar containers
set(XNOTE_LIBARCHIVE_VERSION 3.8.12)
set(XNOTE_LIBARCHIVE_URL "https://github.com/libarchive/libarchive/releases/download/v${XNOTE_LIBARCHIVE_VERSION}/libarchive-${XNOTE_LIBARCHIVE_VERSION}.tar.xz")
set(XNOTE_LIBARCHIVE_SHA256 eee4c0cd98fd69ca77fa1d8aaca8fc5ecbb93551f3f577ab4fa81cee86faa950)

# libharu (Zlib/libpng): PDF export
set(XNOTE_LIBHARU_VERSION 2.4.6)
set(XNOTE_LIBHARU_URL "https://github.com/libharu/libharu/archive/refs/tags/v${XNOTE_LIBHARU_VERSION}.tar.gz")
set(XNOTE_LIBHARU_SHA256 ec8f327520d1d354ce58b5d2af75b64f380cddc522437c169463b39760921348)

# curl (curl license): every outgoing request
set(XNOTE_CURL_VERSION 8.24.0)
set(XNOTE_CURL_URL "https://github.com/curl/curl/releases/download/curl-8_24_0/curl-${XNOTE_CURL_VERSION}.tar.xz")
set(XNOTE_CURL_SHA256 fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174)

# lexbor (Apache-2.0): HTML of the cleaned reader
set(XNOTE_LEXBOR_VERSION 3.0.0)
set(XNOTE_LEXBOR_URL "https://github.com/lexbor/lexbor/archive/refs/tags/v${XNOTE_LEXBOR_VERSION}.tar.gz")
set(XNOTE_LEXBOR_SHA256 eafaa79ef9871f0bbb1978eda8677d184f7ecdcaa203d7cd25b3f86e32c014c2)

# libevent (BSD-3-Clause): the Tor client
set(XNOTE_LIBEVENT_VERSION 2.1.12-stable)
set(XNOTE_LIBEVENT_URL "https://github.com/libevent/libevent/releases/download/release-${XNOTE_LIBEVENT_VERSION}/libevent-${XNOTE_LIBEVENT_VERSION}.tar.gz")
set(XNOTE_LIBEVENT_SHA256 92e6de1be9ec176428fd2367677e61ceffc2ee1cb119035037a27d346b0403bb)

# Tor (BSD-3-Clause): libtor linked in the binary, XNOTE_WITH_TOR
set(XNOTE_TOR_VERSION 0.4.9.18)
set(XNOTE_TOR_URL "https://dist.torproject.org/tor-${XNOTE_TOR_VERSION}.tar.gz")
set(XNOTE_TOR_SHA256 d40321e3b9fadd8783e2c9d1606586592f2c65184b1c6e81d1fbe3fd586cdc59)
