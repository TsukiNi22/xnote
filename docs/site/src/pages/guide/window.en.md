+++
title = "The app window"
summary = "The window backends (WebKitGTK, WebView2, Chromium or Edge --app, default browser), what each leaves on disk and what happens when none is usable."
section = "guide"
order = 6
keywords = "window webview webkitgtk webview2 chromium edge app browser backend ram profile sensitive --window none address fallback"
+++

xnote shows its UI in a window of the first usable backend. `--window auto` (the default) walks this list; `--window webview|app|browser|none` forces one, and `--no-window` is `--window none`.

## Backends {#backends}

| Backend | Linux | Windows | Traces on disk |
|---|---|---|---|
| `webview` | WebKitGTK 6.0, else 4.1, loaded at run time (nothing is linked) | WebView2 (InPrivate) | none |
| `app` | Chromium-like `--app` window: `chromium`, `chromium-browser`, `google-chrome`, `brave` | Edge `--app` | a RAM profile, wiped at close |
| `browser` | `xdg-open` (default browser) | the default browser | yes |
| `none` | prints the address | prints the address | none |

The webview window has no cache, cookie or storage on disk, no context menu, and shows only the origin of the local server; other links and new windows are ignored. The inspector exists in Debug builds only. A Chromium window uses a private profile in `$XDG_RUNTIME_DIR` or `/dev/shm`, zeroed and removed when the window ends; the browser dies with xnote.

## Sensitive bases {#sensitive}

The default browser keeps history and cache, so it is used only when the base is plain: an Open base given on the command line, or `--demo`. For a sealed or sensitive base, and for the picker (which may open one), the chain skips it. Edge `--app` is refused on Windows for the same reason: its profile is in the temp folder. With nothing usable left, xnote prints the launch address and waits; a forced backend that is missing is an error.

## Closing {#closing}

Closing the window, `Esc` three times or a wipe ends the run. On Windows the window child runs in a Job object that kills it if xnote ends any way. The title of the window is the listed name of the base.

> [!NOTE]
> The Windows window, Edge `--app` and the job-object kill are checked under wine only until a real Windows run: see [Known limits](page:known-limits#limits).
