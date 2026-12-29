#!/usr/bin/env bash
# Text captures of the screens of the terminal interface on the demo base, at several sizes and both languages.
# Usage: tty-shots.sh <xnote binary> <output folder>. Own tmux server and own HOME, both removed at the end.
set -euo pipefail

binary="$1"
out="$2"
home="$(mktemp -d)"
socket="xnote-shots-$$"

cleanup() {
    tmux -L "$socket" kill-server 2>/dev/null || true
    rm -rf "$home"
}
trap cleanup EXIT

mkdir -p "$out"

capture() { # <name>
    sleep 0.6
    { echo "===== $1 ====="; tmux -L "$socket" capture-pane -p -t shots; } >> "$out/$size-$lang.txt"
}

keys() {
    tmux -L "$socket" send-keys -t shots "$@"
    sleep 0.3
}

for lang in en_US fr_FR; do
    for size in 40x20 80x24 200x50; do
        rm -rf "${home:?}/run"
        mkdir -p "$home/run"
        tmux -L "$socket" new-session -d -s shots -x "${size%x*}" -y "${size#*x}" \
            "env HOME=$home/run XDG_CONFIG_HOME=$home/run/config XDG_DATA_HOME=$home/run/data LANG=$lang.UTF-8 LC_ALL=$lang.UTF-8 '$binary' --demo --tty 2>&1; sleep 60"
        sleep 3
        capture 01-start
        keys Enter
        capture 02-pages
        keys Enter
        capture 03-reader
        keys e
        capture 04-editor
        keys Escape
        sleep 0.3
        keys Escape
        keys Escape
        keys /
        keys zzzz
        capture 05-filter-empty
        keys Escape
        keys n
        keys "A very long title that does not fit on a narrow terminal and goes on and on to see what happens to it" Enter Enter "body"
        capture 06-editor-long
        keys C-s
        capture 07-saved
        keys '?'
        capture 08-help
        keys Escape
        keys s
        capture 09-settings
        tmux -L "$socket" kill-session -t shots
    done
done

ls -l "$out"
