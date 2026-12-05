+++
title = "Terminal UI"
summary = "xnote --tty: the picker, unlock, pages, settings and panic in a terminal, its styles, colors, keys and gaps."
section = "guide"
order = 7
keywords = "tty terminal ui console keys styles rounded rails powerline plain phosphor color no_color mouse editor visual panic esc"
+++

`xnote --tty` runs the same bases, services and guard as the web UI in a terminal (it needs one: with no terminal on input or output the start fails with `TtyNoTerminal`). The local server runs beside it and its address, with a launch ticket, is in the settings screen.

## Screens and keys {#screens}

| Screen | Keys |
|---|---|
| Picker | Up / Down / `1`-`9`, Enter opens or unlocks, `s` settings, `r` rescan, `?` help, `q` quit |
| Unlock | the passphrase shows as dots, Backspace, Ctrl+U, Enter, Esc; wrong (tries left), destroyed and busy are shown |
| Pages | Enter read, `n` new, `/` filter by title, `l` lock, `b` bases, `r` reload, `q` (twice on a sensitive base) |
| Reader | Up / Down / PgUp / PgDn / Space / Home / End, `e` edit, Esc back |
| Editor | Ctrl+S save, Esc cancel (twice if changed), arrows, Ctrl+A / Ctrl+E / Ctrl+K |
| Settings | language, style, theme, and the base, mode, level, access, web address, colors, size |

The mouse works too: the wheel scrolls, a click selects a row, a second click opens it. English and French follow `LC_ALL`, `LC_MESSAGES` or `LANG` and can be changed in the settings.

The terminal also has the [install wizard](page:install-wizard#steps) of the main app (folder or drive, system, mode, protection, name, passphrase twice, summary, run, launch of the copy), the discovery of a folder of bases (`d`) and the settings of an unlocked encrypted base (listing name, display name, failure limit). The web and the terminal share one open base: Enter on an unlocked row joins it, and locking from either side locks both.

## Styles and colors {#styles}

Five styles: `rounded`, `rails`, `powerline` (needs a powerline font), `plain` and `phosphor`. Colors are 16, 256 or true color from `COLORTERM` and `TERM`; `NO_COLOR` keeps bold, underline and reverse only. The screen follows a resize and Linux and Windows consoles are supported (UTF-8). Style, language and theme last for the session only.

## Editing and secrets {#secrets}

A page of an Open base is edited in `$VISUAL` / `$EDITOR` on a private temporary file zeroed and removed afterwards. A page of an encrypted base is edited only in the editor of the terminal, in memory: never a file. A passphrase goes straight into a locked buffer, one character at a time, and is never echoed.

## Panic and wipe {#panic}

`Esc` three times within 1.2 seconds while a sealed or sensitive base is unlocked wipes it, then erases the screen and its scrollback and resets the terminal. A wipe from any other trigger (heartbeat, idle, sleep, screen lock, unplug, signal) does the same and ends the UI. With nothing sensitive open, `Esc` is a plain back.

> [!NOTE]
> Gaps: no search beyond the title filter, no delete, history or links of a page, no stored style or language, and the terminal wizard has no duress passphrase, failure limit or alias at creation (the failure limit can be changed later in the settings) ([Known limits](page:known-limits#limits)).
