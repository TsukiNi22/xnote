#!/usr/bin/env bash
#**************************************************************#
#Edition:
#**  24/12/2026 by Tsukini
#
#File Name:
#**  bundle_windows.sh
#
#File Description:
#**  Windows release files of an xnote.exe already built at the root: dist/xnote-windows-x64.zip (libx collects the DLLs)
#**  and, with --installer, dist/xnote-windows-x64-setup.exe (NSIS, same files)
#**  scripts/bundle_windows.sh --payload <Linux xnote> [--build <folder>] [--installer]
#**************************************************************#

set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
sysroot="${MINGW_SYSROOT:-/usr/x86_64-w64-mingw32/sys-root/mingw}"
name="xnote-windows-x64"
zip_file="${root_dir}/dist/${name}.zip"
setup_file="${root_dir}/dist/${name}-setup.exe"
build_dir="${root_dir}/build"
payload=""
installer=0

fail() { echo "bundle_windows: $*" >&2; exit 1; }
usage() { fail "usage: scripts/bundle_windows.sh --payload <Linux xnote> [--build <folder>] [--installer]"; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --payload) [[ $# -gt 1 ]] || usage; payload="$2"; shift 2 ;;
        --build) [[ $# -gt 1 ]] || usage; build_dir="$2"; shift 2 ;;
        --installer) installer=1; shift ;;
        *) usage ;;
    esac
done

# libx: the checkout of the CI (.libx), else the repository beside this one
libx_ci="${LIBX_CI:-}"
for folder in "${root_dir}/.libx/ci/scripts" "${root_dir}/../libx/ci/scripts"; do
    [[ -z "$libx_ci" && -f "${folder}/bundle-windows.sh" ]] && libx_ci="$folder"
done
[[ -f "${libx_ci}/bundle-windows.sh" ]] || fail "libx not found (LIBX_CI=<libx>/ci/scripts)"

loader="${XNOTE_WEBVIEW2_LOADER:-${build_dir}/_webview2/runtimes/win-x64/native/WebView2Loader.dll}"
[[ -f "${root_dir}/xnote.exe" ]] || fail "xnote.exe not built"
[[ -n "$payload" && -f "$payload" ]] || usage
[[ -f "$loader" ]] || fail "WebView2Loader.dll not found (configure with -DXNOTE_PAYLOAD, or XNOTE_WEBVIEW2_LOADER=<dll>)"
command -v unzip > /dev/null || fail "unzip missing"
if [[ "$installer" -eq 1 ]]; then
    command -v makensis > /dev/null || fail "makensis missing (mingw32-nsis)"
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# Beside the exe: the WebView2 loader, the binary of the other system (install wizard), the licences and install.ps1
stage="${work}/stage"
mkdir -p "${stage}/payload" "${stage}/licenses"
cp "$payload" "${stage}/payload/xnote"
cp "$loader" "${stage}/WebView2Loader.dll"
cp "${root_dir}/LICENSE" "${root_dir}/THIRD_PARTY_NOTICES.md" "${libx_ci}/install.ps1" "$stage/"
cp "${root_dir}/web/vendor/pdfjs/LICENSE" "${stage}/licenses/Apache-2.0.txt" # OpenSSL, lexbor, PDF.js
cp "${root_dir}/third_party/webview2/LICENSE" "${stage}/licenses/WebView2.txt"
for package in mingw64-crt mingw64-winpthreads; do # runtime linked in the exe
    if [[ -d "/usr/share/licenses/${package}" ]]; then cp -r "/usr/share/licenses/${package}" "${stage}/licenses/"; fi
done

mkdir -p "${root_dir}/dist"
bash "${libx_ci}/bundle-windows.sh" "${root_dir}/xnote.exe" "$zip_file" "$stage"/*

# A build without the static dependencies ships DLLs of the sysroot: the licences of their packages with them
extra="${work}/extra/${name}/licenses"
while read -r dll; do
    [[ -f "${sysroot}/bin/${dll}" ]] || continue
    package="$(rpm -qf --qf '%{NAME}' "${sysroot}/bin/${dll}")" || fail "no package owns ${dll}: its licence is unknown"
    [[ -d "/usr/share/licenses/${package}" ]] || fail "no licence file for ${dll} (${package})"
    mkdir -p "$extra"
    cp -r "/usr/share/licenses/${package}" "$extra/"
done < <(unzip -Z1 "$zip_file" | sed -n 's|.*/\([^/]*\.dll\)$|\1|p')
if [[ -d "$extra" ]]; then (cd "${work}/extra" && zip -qr "$zip_file" "$name"); fi
echo "bundle_windows: ${zip_file}"

# Installer: the files of the zip, and the list the uninstaller removes (files, then the folders, deepest first)
if [[ "$installer" -eq 1 ]]; then
    unzip -q "$zip_file" -d "${work}/unzipped"
    list="${work}/files.nsh"
    (
        cd "${work}/unzipped/${name}"
        find . -type f | sed 's|^\./||; s|/|\\|g; s|.*|Delete "$INSTDIR\\&"|'
        find . -depth -mindepth 1 -type d | sed 's|^\./||; s|/|\\|g; s|.*|RMDir "$INSTDIR\\&"|'
    ) > "$list"
    version="$(sed -n 's/^project(${TARGET} VERSION \([0-9.]*\) .*/\1/p' "${root_dir}/CMakeLists.txt")"
    [[ -n "$version" ]] || fail "version not found in CMakeLists.txt"
    makensis -V2 -DVERSION="$version" -DSOURCE="${work}/unzipped/${name}" -DFILES="$list" -DOUTFILE="$setup_file" \
        "${root_dir}/packaging/windows/xnote.nsi"
    echo "bundle_windows: ${setup_file}"
fi
