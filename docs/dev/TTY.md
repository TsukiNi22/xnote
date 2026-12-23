# Terminal UI: `xnote --tty` (task 3.D)

How the `tty/` module of [ARCHITECTURE.md](ARCHITECTURE.md) (sections 1, 2, 6) is built. The look comes from the POC
(`web/js/views/app/tty/14-tty-model.js`, `15-tty.js`, `web/styles/tty-styles.js`, SPEC "Look and focus rules").

## Start
- `--tty` forces it (`Role::Tty`, `App::runTty_` in `core/App-tty.cpp`). Without a terminal (standard input or output is not one)
  the start fails with `TtyNoTerminal` before anything runs.
- The local server and the guard run beside the terminal, as in the window run: the address of the web UI (with its launch
  ticket) is in the settings screen, so a browser can be opened beside. There is no flag to turn the server off yet.
- Automatic start (no window backend and a terminal) is a hook of the window chain (3.A): `tty::is_terminal()` answers the
  second half; the call is added with the integration task.
- Language: `LC_ALL`, `LC_MESSAGES`, `LANG` (`en` or `fr`), changeable in the settings. Style, language and theme are for the
  session only (no stored settings yet).

## Layers
| File | Role |
|---|---|
| `Text` | UTF-8 decode / encode, cell width (wide, combining), fit, pad, wrap |
| `Grid` | cells (char, fg, bg, flags), clipping, ANSI rendering at 4 depths |
| `Painter` | the 5 styles and the graphite + signal green palette (dark, light; phosphor always dark): title, panel, row, message, key hints |
| `KeyParser` | bytes to keys: UTF-8, CSI / SS3 (arrows, Home, End, PgUp, PgDn, Del, F1, Shift+Tab), SGR mouse, Ctrl, Alt; a lone ESC waits 30 ms |
| `PanicKeys`, `panic_sequence` | Esc x3 within 1.2 s (same rule as the web) and the erasing sequence |
| `ITerminal` | raw mode, size, depth, bytes in / out. `linux/Terminal.cpp` (libutils `platform::tcgetattr`, poll), `windows/Terminal.cpp` (console modes, `ReadConsoleInputW`) |
| `Editor` | `$VISUAL` / `$EDITOR` on a private temporary file, for Open bases only (`linux/`, `windows/`) |
| `TextEditor` | the in-terminal editor (encrypted bases) |
| `Tty` | the screens and the loop; `Tty-draw.cpp` draws them |

The screens never reimplement a service: the picker is `install::BaseCatalog` (`list`, `open`, `unlock`, `lock`), the pages are
`api::IRecordStore` (`list`, `get`, `create`, `update`) with `notebook::Check::normalize` and `Page::text`, the lock and the
panic go through the callbacks of `Services` (`Api::lockBase`, `Guard::panic`), and a base opened here is registered in the
API and watched by the guard exactly like one opened by the web routes.

## Screens
| Screen | Keys |
|---|---|
| Picker (bases, level, state, refused ones) | Up / Down / 1-9, Enter open or unlock, `s` settings, `r` rescan, `?`, `q` |
| Unlock | typed characters shown as dots, Backspace, Ctrl+U, Enter, Esc; wrong (attempts left), destroyed, busy |
| Pages (title filter, folder) | Enter read, `n` new, `/` filter, `l` lock, `b` bases, `s`, `r` reload, `q` (twice on a sensitive base) |
| Reader (pager) | Up / Down / PgUp / PgDn / Space / Home / End, `e` edit, Esc back |
| Editor | Ctrl+S save, Esc cancel (twice when the text changed), arrows, Ctrl+A / Ctrl+E / Ctrl+K |
| Settings | language, style (5), theme; base, mode, level, access, web address, colors, size |
| Help | the keys of every screen and the panic |

The mouse (SGR): wheel scrolls lists and the pager, a click selects a row, a second click opens it.

## Secrets
- A passphrase goes from the key parser (a fixed buffer wiped after each read) to a `crypto::SecureBuffer` one UTF-8 byte
  sequence at a time; the screen draws one dot per character and nothing else. The buffer is cleared (wiped, freed) after each
  attempt and when the unlock is left. It is never in a `std::string`, a frame or a message.
- Pages of an encrypted base are edited only in the in-terminal editor (memory, wiped when left): never a temporary file.
  The external editor is used for an Open base only; its file is 0600 (`mkstemp`), zeroed and removed after the run.

## Panic, wipe, guard
- Esc x3 within 1.2 s while a sealed or sensitive base is unlocked (`Guard::armed`): `Guard::panic()`, then the screen is erased:
  leave the alternate screen, `ESC[2J`, `ESC[3J` (scrollback), cursor home and shown, mouse and paste modes off, attributes
  reset, `ESC c`. With nothing sensitive open the key is a plain Esc (back).
- A wipe from another trigger (heartbeat, idle, sleep, screen lock, unplug, signal) is seen at the next pass of the loop
  (`Guard::wiped`): same erasing sequence, then the UI ends.
- Every key is activity for the guard (`Guard::touch`, the idle trigger); every pass of the loop (100 ms) is its heartbeat
  (`Guard::beat`), the part of the web page's `POST /heartbeat`.
- Ctrl+C is a key in raw mode: it quits (the bases close as with `q`). A `SIGTERM` or `SIGINT` from outside ends the loop and,
  with a sensitive base open, is a wipe, as in the window run.

## Terminal
- Colors: `NO_COLOR` (set, not empty) none (bold, underline, reverse only, the selected row is reversed); `COLORTERM`
  truecolor / 24bit; `TERM` with `256color`; else 16. Windows: true color (virtual terminal processing).
- Resize: the size is read every pass of the loop (`TIOCGWINSZ`, `GetConsoleScreenBufferInfo`): no `SIGWINCH` handler.
  Under 40x10 a message asks for more room; under 16 rows the title is one line.
- UTF-8 input and output; Windows: the console code page is set to UTF-8 and restored.
- Only the rows that changed are written; the alternate screen keeps the scrollback clean.
- The powerline style needs a powerline font (the arrow U+E0B0).

## Install, discovery, settings, shared base (3.Z)
Over the same services as the web routes (`install::Wizard::check` / `run` / `launch`, `Targets`, `BaseCatalog::scan` / `setListing`):
- **Wizard** (main app role): starts on an empty list, `w` from the picker. Steps: folder or removable drive, system (when both
  binaries are in the package), mode, protection (only a Profiler chooses: a Notebook is always Open, a Vault is encrypted at least),
  name, passphrase twice (dots only, at least 8 characters, wiped as soon as the run ends), summary with the warnings of
  `Wizard::check`, the run on a thread with its stage, then Enter starts the copy (`Wizard::launch`). Esc steps back. Not in the
  terminal: the duress passphrase, the failure limit and the alias at creation (the web wizard has them; the settings below change the
  last two later).
- **Discovery**: `d` on the picker asks a folder and adds its bases to the list (`BaseCatalog::scan`).
- **Settings of a base** (an unlocked encrypted base, not the main app): listing name, display name and failure limit
  (`BaseCatalog::setListing`, the rules of `PUT /bases/{b}/settings`); the main app shows where they are changed.
- **Shared base**: a base the web UI unlocked is listed UNLOCKED and Enter joins it (`Api::find`: one open base, one registry); locking
  from the terminal locks it for both. Without a registry (the tests) the screen says it is unlocked elsewhere.
- **Start**: `--tty`, or the window chain found nothing and stdin / stdout are a terminal. `--tty` ignores `--window`.

## Not there yet
- Searching beyond the title filter (M5), the other modes (Profiler, Vault) as screens, page delete / history / links.
- Stored settings (language, style, theme).
