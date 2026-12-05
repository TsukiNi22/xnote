+++
title = "Bases and levels"
summary = "The bases picker, the levels Open, Encrypted and Restricted, creating a sealed base, unlocking and locking it."
section = "guide"
order = 2
keywords = "bases picker levels open encrypted sensitive restricted sealed create alias display name passphrase unlock lock read-only notebook profiler vault"
+++

## The picker {#picker}

xnote lists the bases it finds next to the binary and in the install folder without opening any. Each one shows its name (the display name if it has one, else its alias), its mode, its level, and whether it is locked, open or read-only. A base the main application cannot open (a level above Open) is flagged: open it with the role that accepts it.

## The install folder {#folder}

The picker looks in the install folder: `--bases-dir <folder>` if given, else a `bases` folder next to the binary if it exists, else `$XDG_DATA_HOME/xnote/bases` (`~/.local/share/xnote/bases`) on Linux or `%LOCALAPPDATA%\xnote\bases` on Windows. It also lists the bases next to the binary. With no base open, xnote starts on the picker.

## Levels {#levels}

A level is two switches, *encrypted* and *sensitive*.

| Level | Encrypted | Sensitive | Stored as | What it means |
|---|---|---|---|---|
| Open | no | no | a folder with a SQLite file | readable by anyone with the folder |
| Encrypted | yes | no | one sealed file `base.xnote` | needs the passphrase to read |
| Sensitive only | no | yes | a folder | memory hardening and the wipes, nothing to unlock |
| Restricted | yes | yes | one sealed file | encrypted, in locked RAM only, wiped on every trigger |

A sensitive base keeps nothing in the browser storage, is served with `no-store`, and is wiped on panic, heartbeat loss, idle, sleep, screen lock or an unplugged medium ([Lock, panic and protections](page:lock-and-panic#triggers)). The mode limits the level:

| Mode | Levels accepted |
|---|---|
| Notebook | Open only |
| Vault | encrypted at least |
| Profiler | any level |

The mode and the level are fixed at creation: the interface offers no level change afterwards.

## Create a sealed base {#create}

Choose the mode, then a preset (Open, Restricted or Custom with the two switches) and the options:

- **Name and alias**: the real name stays encrypted. The listing shows an alias drawn from a theme (animals, objects, plants, minerals): `Otter`, then `Otter (2)` for a duplicate. A display name in clear text is possible but only after you acknowledge that anyone with the file can read it.
- **Passphrase**: typed twice, 1 to 1024 bytes. It is never kept in a string: it goes to a locked buffer that is zeroed after use.
- **Duress passphrase** (optional): see [Duress and self-destruct](page:lock-and-panic#duress).
- **Failures before self-destruct**: 1 to 50, 5 by default, 0 for none.

The new base is created already unlocked, in a random folder named `b-` and 12 hex digits so that the folder name leaks nothing.

> [!NOTE]
> Argon2id costs about 64 MiB of memory and a moment of CPU: an unlock or a create takes a second or more, on purpose. One derivation runs at a time.

## Open a base {#open}

An Open base has nothing to unlock: the picker offers to open it, also read-only (`POST /bases/{b}/open`, every write is then refused). An encrypted base answers 409 `install.sealed` there: use unlock. An Open base stays open until the app ends, and Lock on it answers 409 `install.not_sealed`.

## Unlock and lock {#unlock}

Unlock (sealed bases) asks for the passphrase and can open the base read-only (every write is then refused). A wrong passphrase shows the attempts left; at zero the base is destroyed and disappears from the picker. Lock saves the base, zeroes every secret and returns to the picker; the page forgets its data.

> [!WARNING]
> The unlock and the lock work on sealed bases. A lock that cannot save still locks: the writes since the last save (at most 250 ms of them, a save follows every commit) are lost.
