#!/bin/bash
set -euo pipefail

# Portable Linux binary of xnote: static dependencies, libutils and libx from source, static libstdc++ / libgcc; only the
# glibc of the system is left, so it is built on the oldest system it must run on (container of the CI: AlmaLinux 8)
# Usage: scripts/portable.sh
#   XNOTE_PORTABLE_ROOT   work folder: sources, prefix, build (default: ~/.cache/xnote-portable)
#   XNOTE_LIBUTILS_REF    tag of libutils (default below), XNOTE_LIBUTILS_SRC a local source folder instead
#   XNOTE_LIBX_REF        tag of libx (default below), XNOTE_LIBX_SRC a local source folder instead
#   XNOTE_GLIBC_MAX       newest glibc symbol version allowed in the binary (default: 2.28)
#   XNOTE_DEPS_JOBS       parallel jobs of every build (default: 2)
# Result: ./xnote at the root of the repository

# Vars definition
root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
work_dir="${XNOTE_PORTABLE_ROOT:-${HOME}/.cache/xnote-portable}"
prefix="${work_dir}/prefix"
jobs="${XNOTE_DEPS_JOBS:-2}"
libutils_ref="${XNOTE_LIBUTILS_REF:-v5.3.1-pre}"
libx_ref="${XNOTE_LIBX_REF:-v0.7.0}"
glibc_max="${XNOTE_GLIBC_MAX:-2.28}"

# Functions
log() {
    echo "portable: $*" >&2
}

fail() {
    echo "::error title=Portable build::$*" >&2
    exit 1
}

# Source folder of a library: the one given, else a shallow clone of its tag
source_of() {
    local name="$1"
    local ref="$2"
    local given="$3"
    local target="${work_dir}/src/${name}-${ref}"

    if [[ -n "$given" ]]; then
        echo "$given"
        return
    fi
    if [[ ! -d "$target" ]]; then
        git clone --quiet --depth 1 --branch "$ref" "https://github.com/TsukiNi22/${name}.git" "$target" \
            || fail "${name} ${ref}: clone failed"
    fi
    echo "$target"
}

install_library() {
    local name="$1"
    local source="$2"
    local build="${work_dir}/build/${name}"

    log "${name} from ${source}"
    nice -n 19 cmake -S "$source" -B "$build" -DCMAKE_BUILD_TYPE=Optimized -DCMAKE_INSTALL_PREFIX="$prefix" \
        -DCMAKE_PREFIX_PATH="${prefix};${deps_prefix}" -DOPENSSL_ROOT_DIR="$deps_prefix" -DOPENSSL_USE_STATIC_LIBS=ON >&2 \
        || fail "${name}: configure failed"
    nice -n 19 cmake --build "$build" --parallel "$jobs" >&2 || fail "${name}: build failed"
    cmake --install "$build" >&2 || fail "${name}: install failed"
}

mkdir -p "${work_dir}/src" "$prefix"
deps_prefix="$(XNOTE_DEPS_JOBS="$jobs" "${root_dir}/scripts/deps.sh" linux | tail -n 1)"

install_library libutils "$(source_of libutils "$libutils_ref" "${XNOTE_LIBUTILS_SRC:-}")"
install_library libx "$(source_of libx "$libx_ref" "${XNOTE_LIBX_SRC:-}")"

log "xnote"
nice -n 19 cmake -S "$root_dir" -B "${work_dir}/build/xnote" -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_STATIC_DEPS=ON \
    -DXNOTE_PORTABLE=ON -DCMAKE_PREFIX_PATH="$prefix" >&2 || fail "xnote: configure failed"
nice -n 19 cmake --build "${work_dir}/build/xnote" --target xnote --parallel "$jobs" >&2 || fail "xnote: build failed"
[[ -x "${root_dir}/xnote" ]] || fail "no xnote at the root of the repository"

# Nothing but the C library of the system is left, and no symbol newer than the oldest supported one
foreign="$(objdump -p "${root_dir}/xnote" | awk '$1 == "NEEDED" {print $2}' \
    | grep -Ev '^(libc|libm|libdl|libpthread|librt|libresolv|ld-linux[^.]*)\.so' || true)"
[[ -z "$foreign" ]] || fail "shared libraries left: $(echo "$foreign" | tr '\n' ' ')"
newest="$(objdump -T "${root_dir}/xnote" | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -Vu | tail -n 1)"
[[ "$(printf '%s\n%s\n' "$newest" "$glibc_max" | sort -V | tail -n 1)" = "$glibc_max" ]] \
    || fail "needs glibc ${newest}, newer than ${glibc_max}"
log "${root_dir}/xnote (glibc ${newest} or newer)"
