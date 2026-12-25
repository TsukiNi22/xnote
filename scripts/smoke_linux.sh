#!/usr/bin/env bash
#**************************************************************#
#Edition:
#**  25/12/2026 by Tsukini
#
#File Name:
#**  smoke_linux.sh
#
#File Description:
#**  Smoke test of the packages in a clean container of one distribution (CI: build-packages.yml): install the global
#**  package and one variant, then --version, the server of the demo base, its page and one API route on the loopback
#**  scripts/smoke_linux.sh <folder of the packages> <rpm|deb|pacman> <op|db|as> [mingw]
#**  mingw: the mingw64-* packages (xnote.exe), run with wine. Run as root in a throw away container only
#**************************************************************#

set -euo pipefail

fail() { echo "::error title=Smoke test::$*" >&2; exit 1; }
usage() { fail "usage: scripts/smoke_linux.sh <folder> <rpm|deb|pacman> <op|db|as> [mingw]"; }

[[ $# -ge 3 ]] || usage
packages="$(cd "$1" && pwd)"
format="$2"
variant="$3"
target="${4:-linux}"

# Files of the run: the global package and the variant one (the op variant is what the global one depends on)
pick() { # <name pattern>
    local file
    file="$(find "$packages" -maxdepth 2 -type f -name "$1" | sort -V | tail -n 1)"
    [[ -n "$file" ]] || fail "no package $1"
    echo "$file"
}

files=()
case "$target:$format" in
    linux:rpm | linux:deb)
        files+=("$(pick "xnote-${variant}-*-Linux-bin.${format}")")
        [[ "$variant" != "op" ]] || files+=("$(pick "xnote-pre-[0-9]*-Linux.${format}")")
        ;;
    linux:pacman)
        files+=("$(pick "xnote-${variant}-pre-*.pkg.tar.zst")")
        [[ "$variant" != "op" ]] || files+=("$(pick "xnote-pre-[0-9]*-any.pkg.tar.zst")")
        ;;
    mingw:rpm | mingw:deb)
        files+=("$(pick "mingw64-xnote-${variant}-*-win64-bin.${format}")")
        [[ "$variant" != "op" ]] || files+=("$(pick "mingw64-xnote-pre-[0-9]*-win64.${format}")")
        ;;
    *) usage ;;
esac
printf 'smoke: install %s\n' "${files[@]##*/}"

# Nothing but the package manager of the distribution: what the package needs, it must declare
case "$format" in
    rpm) dnf install -y "${files[@]}" ;;
    deb) apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${files[@]}" ;;
    pacman) pacman -Sy --noconfirm && pacman -U --noconfirm "${files[@]}" ;;
esac

# The test tools come after the package, so they cannot bring one of its missing dependencies
case "$format" in
    rpm) dnf install -y curl ;;
    deb) DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends curl ca-certificates ;;
    pacman) pacman -S --noconfirm --needed curl ;;
esac

home="$(mktemp -d)"
export HOME="$home" XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_STATE_HOME="$home/state"
export XDG_CACHE_HOME="$home/cache" XDG_RUNTIME_DIR="$home/run"
mkdir -m 700 "$XDG_RUNTIME_DIR"

if [[ "$target" == "mingw" ]]; then
    case "$format" in
        rpm) dnf install -y wine-core ;;
        deb) DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends wine wine64 ;;
    esac
    exe="$(find /usr/x86_64-w64-mingw32 -type f -name xnote.exe -path '*bin/xnote.exe' | head -n 1)"
    [[ -n "$exe" ]] || fail "no xnote.exe installed"
    wine="$(command -v wine64 || command -v wine || true)"
    [[ -n "$wine" ]] || wine=/usr/lib/wine/wine64
    export WINEPREFIX="$home/wine" WINEDEBUG=-all WINEDLLOVERRIDES="mscoree=d;mshtml=d;winemenubuilder.exe=d"
    # A new prefix takes minutes with some wine builds: made first, so the time limits below are for xnote only
    timeout 900 "$wine" wineboot -i > "$home/wineboot.log" 2>&1 || { cat "$home/wineboot.log"; fail "wine did not start"; }
    echo "smoke: wine prefix ready"
    run=("$wine" "$exe")
else
    run=("$(command -v xnote)")
    "${run[0]}" --version
    export ASAN_OPTIONS=detect_leaks=0 # no ptrace in a container: the leak check cannot run
fi

version="$(timeout 120 "${run[@]}" --version)"
echo "smoke: $version"
grep -q '[0-9]\+\.[0-9]\+\.[0-9]\+' <<< "$version" || fail "--version prints no version"

log="$home/xnote.log"
"${run[@]}" --demo --window none > "$log" 2>&1 &
pid=$!
trap 'kill "$pid" 2> /dev/null || true' EXIT # only the server started above

url=""
for _ in $(seq 1 90); do
    url="$(grep -o 'http://127\.0\.0\.1:[0-9]*/?ticket=[0-9A-Za-z_-]*' "$log" | head -n 1 || true)"
    [[ -z "$url" ]] || break
    kill -0 "$pid" 2> /dev/null || { cat "$log"; fail "xnote ended before its server started"; }
    sleep 1
done
[[ -n "$url" ]] || { cat "$log"; fail "no launch URL printed"; }

curl -fsS -L --compressed --max-time 30 -c "$home/jar" -b "$home/jar" -o "$home/page.html" "$url" || { cat "$log"; fail "no page"; }
grep -qi '<html' "$home/page.html" || fail "the answer is not the page"
base="${url%%/\?ticket=*}"
curl -fsS --max-time 30 -b "$home/jar" -o "$home/session.json" "$base/api/v1/session" || fail "no API answer"
echo "smoke: page and /api/v1/session answered"
