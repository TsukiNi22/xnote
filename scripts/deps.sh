#!/bin/bash
set -euo pipefail

# Static deps of xnote (zlib, OpenSSL, zstd, xz, libarchive, libharu, curl, lexbor, libevent, Tor): built once by cmake/deps/superbuild into ~/.cache/xnote-deps/<triplet>
# Usage: scripts/deps.sh [linux|mingw|all]   (default: linux)
#   XNOTE_DEPS_ROOT   root of the prefixes (default: ~/.cache/xnote-deps)
#   XNOTE_DEPS_JOBS   parallel jobs of each build (default: 2)
# Idempotent: a prefix whose stamp matches cmake/deps/superbuild is kept. Logs on stderr, the prefixes on stdout.
# Then: cmake -S . -B build -DXNOTE_STATIC_DEPS=ON (the prefix of the triplet is found by itself)

# Vars definition
root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
superbuild_dir="${root_dir}/cmake/deps/superbuild"
deps_root="${XNOTE_DEPS_ROOT:-${HOME}/.cache/xnote-deps}"
jobs="${XNOTE_DEPS_JOBS:-2}"
selection="${1:-linux}"

# Functions
log() {
    echo "deps: $*" >&2
}

fail() {
    echo "::error title=Static deps::$*" >&2
    exit 1
}

build_target() {
    local name="$1"
    local triplet="$2"
    local toolchain=()
    local prefix="${deps_root}/${triplet}"
    local build_dir="${deps_root}/build/${triplet}"
    local stamp="${prefix}/xnote-deps.stamp"
    local key

    if [[ "$name" = "mingw" ]]; then
        toolchain=("-DCMAKE_TOOLCHAIN_FILE=${root_dir}/cmake/toolchain/mingw-w64.cmake")
    fi
    key="$(cmake -P "${superbuild_dir}/prefix.cmake")"

    # Already built with the same sources and options
    if [[ -f "$stamp" ]] && [[ "$(cat "$stamp")" = "$key" ]]; then
        log "${triplet} up to date"
        echo "$prefix"
        return
    fi

    # Fresh prefix (an old or half built one is never mixed with the new build)
    log "${triplet}: building the static deps into ${prefix} (${jobs} jobs)"
    rm -rf -- "$prefix" "$build_dir"
    nice -n 19 cmake -S "$superbuild_dir" -B "$build_dir" "${toolchain[@]}" \
        -DXNOTE_DEPS_PREFIX="$prefix" \
        -DXNOTE_DEPS_DOWNLOAD_DIR="${deps_root}/downloads" \
        -DXNOTE_DEPS_JOBS="$jobs" >&2 || fail "${triplet}: superbuild configure failed"
    nice -n 19 cmake --build "$build_dir" >&2 || fail "${triplet}: superbuild build failed (log above)"
    for library in libcrypto.a libssl.a libzstd.a liblzma.a libarchive.a libhpdf.a libcurl.a liblexbor_static.a libevent.a libtor.a; do
        [[ -f "${prefix}/lib/${library}" ]] || fail "${triplet}: no ${library} in ${prefix}/lib"
    done

    # Stamp last: the prefix is used only once complete
    echo "$key" > "$stamp"
    rm -rf -- "$build_dir"
    rmdir -- "${deps_root}/build" 2> /dev/null || true
    log "${triplet} done"
    echo "$prefix"
}

# Execution
command -v cmake > /dev/null || fail "cmake not found"
command -v perl > /dev/null || fail "perl not found (OpenSSL Configure)"
mkdir -p "$deps_root"

# One build at a time on this machine (another run waits for the lock)
if command -v flock > /dev/null; then
    exec 9> "${deps_root}/.lock"
    flock 9
fi

case "$selection" in
    linux)
        build_target linux "$(uname -m)-linux-gnu"
        ;;
    mingw)
        command -v x86_64-w64-mingw32-gcc > /dev/null || fail "x86_64-w64-mingw32-gcc not found (MinGW-w64)"
        build_target mingw x86_64-w64-mingw32
        ;;
    all)
        build_target linux "$(uname -m)-linux-gnu"
        build_target mingw x86_64-w64-mingw32
        ;;
    *)
        fail "unknown target '${selection}' (linux, mingw or all)"
        ;;
esac
