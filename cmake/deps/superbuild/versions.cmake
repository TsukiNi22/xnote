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
