+++
title = "Command line"
summary = "Every command and option of xnote: roles, --window, --tty, --bases-dir, --port, --heartbeat-ttl and the install folder."
section = "reference"
order = 7
keywords = "command line options flags --window --tty --bases-dir --no-window --port --heartbeat-ttl --demo --web-dir serve version licenses"
+++

## Commands {#commands}

| Command | Effect |
|---|---|
| `xnote` | the app: the [role](page:roles#choice) decides the first screen (wizard or picker) |
| `xnote <folder>` | opens a base folder; a missing or empty folder becomes a new Notebook base |
| `xnote --demo` | a temporary Notebook base of fake data, deleted at exit |
| `xnote serve [<folder>]` | the local server only, no window |
| `xnote --tty` | the [terminal UI](page:terminal-ui#screens) |
| `xnote --version`, `--licenses` | the version; the third-party code and its licenses |

## Options {#options}

| Option | Default | Effect |
|---|---|---|
| `--window <backend>` | `auto` | `auto`, `webview`, `app`, `browser` or `none`: see [the app window](page:window#backends); a forced backend that is missing is an error, a forced `browser` for a sensitive base is refused |
| `--no-window` | off | same as `--window none`: prints the launch address and waits for Ctrl+C or SIGTERM |
| `--tty` | off | the terminal UI; needs a terminal |
| `-p`, `--port <port>` | `0` | port of the server, `0` picks a random one |
| `--bases-dir <folder>` | see below | the install folder of the picker; makes the launch a launcher |
| `--heartbeat-ttl <s>` | `20` | seconds without a page heartbeat before a sensitive base is wiped, 2 to 600 |
| `--web-dir <folder>` | embedded | serves the web UI from a folder (development) |
| `-v`, `--verbose <level>` | `basic` | `none`, `basic`, `advanced` or `debug` |
| `-h`, `--help` | | the generated help |

## The install folder {#folder}

`--bases-dir`, else a `bases` folder next to the binary, else `$XDG_DATA_HOME/xnote/bases` (`%LOCALAPPDATA%\xnote\bases` on Windows). Only the first two make a launcher.
