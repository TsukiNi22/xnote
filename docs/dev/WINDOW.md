# Window backends

The core shows the web UI in a window of the first usable backend. `--window auto|webview|app|browser|none` forces one
(`--no-window` is `--window none`). Code: `include/xnote/window/`, `src/xnote/window/`.

## Chain
`choose_window(choice, options, candidates)` (`Window.hpp`) walks the candidates of the system in this order:

| Kind | Linux | Windows | Leaves traces |
|---|---|---|---|
| `Webview` | WebKitGTK 6.0 (GTK 4), then 4.1 (GTK 3), by `dlopen` | WebView2 | no |
| `App` | `chromium`, `chromium-browser`, `google-chrome`, `google-chrome-stable`, `brave-browser`, `brave` found in `PATH` | Edge | no (RAM profile, wiped) |
| `Browser` | `xdg-open` | `ShellExecuteW` | yes |

- A candidate that is not `available()` or whose `make()` throws (no display, no library) is skipped.
- `WindowOptions::sensitive` (a sealed base, a base above level 0, or the picker that may open one): backends with
  `leavesTraces()` are skipped. The core sets it unless a plain base or the demo is the only base given.
- `Auto` with nothing usable gives `nullptr`: the core prints the address (serve or `--tty`). A forced choice that is
  unavailable throws `WindowNoBackend` (or the reason of the failed candidate); a forced browser for a sensitive base
  throws `WindowSensitiveRefused`.

## IWindow
`open(url)`, `wait()` (the GTK loop runs here, on the main thread), `close()` (any thread, wipes what the window keeps),
`focus()` (any thread, raises the window for a second launch of the same base), `tracksClose()`, `leavesTraces()`, `name()`.

## WebKitGTK (Linux)
- Libraries by `dlopen` through `SharedObject`, never unloaded: `libwebkitgtk-6.0.so.4` + `libgtk-4.so.1`, else
  `libwebkit2gtk-4.1.so.0` + `libgtk-3.so.0`, with `libgobject-2.0.so.0` and `libglib-2.0.so.0`. About twenty symbols,
  typed function pointers. Missing library or no display (`WAYLAND_DISPLAY` and `DISPLAY` unset, `gtk_init_check` fails):
  `WindowNoBackend`, the chain goes on.
- Ephemeral `WebKitNetworkSession` (6.0) or `WebKitWebContext` (4.1): no cache, cookie or local storage on disk.
- `decide-policy`: only the origin of the launch URL (and `about:blank`) is shown; other links and new windows are
  ignored (the link handler comes later). `context-menu`: none. Inspector: Debug builds only.
- The window `destroy` signal ends the loop; `close()` quits the loop from any thread.

## Chromium `--app`
`Chromium.hpp`: `RamProfile` (a random `xnote-window-*` folder, 0700, under `profile_root(sensitive)`; wipe overwrites the files with
zeros then removes the tree), `chromium_arguments` (an array, no shell: `--app=<url> --user-data-dir=<profile>
--no-first-run --disable-extensions --incognito ...`), `ChildProcess` (Linux: `fork` + `PR_SET_PDEATHSIG` + own process
group; Windows: Job object). The profile is wiped when the browser ends and by `close()`.
