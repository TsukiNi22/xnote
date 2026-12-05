+++
title = "Roles"
summary = "The three roles of a launch (main app, launcher, serve), how xnote picks one and what each does."
section = "guide"
order = 5
keywords = "roles main launcher serve app discovery wizard picker bases-dir demo install folder next to binary"
+++

xnote picks its role once, at launch, and keeps it until it stops. `GET /api/v1/session` reports it as `appRole`.

## How the role is chosen {#choice}

1. `xnote serve` is **serve**.
2. **launcher** when `--bases-dir` is given, or a base folder is given, or `--demo`, or the `bases` folder next to the binary holds at least one base. The user data folder never makes a launcher.
3. Otherwise **main**: a package install, or a binary with no base around.

`--tty` does not change the role.

## What each role does {#roles}

| Role | Starts on | Can do |
|---|---|---|
| main | a home with the install wizard and the discovery of bases | [install a base](page:install-wizard#steps) on a folder or key, [find bases](#discovery), open Open bases; never changes the settings of a base |
| launcher | the picker of its install | create, unlock, open and lock the bases of that install, change their [settings](page:base-settings#settings) |
| serve | no window | the local server only |

### The main app {#main}

The main app is the one a package puts in `/usr/bin`. It opens Open bases only: a sealed or sensitive base is listed with a warning and has no open button (the API answers `install.level_refused`). The wizard is the exception: it creates a base of any level but closes it at once.

### The launcher {#launcher}

A copy started from an install folder, or on a base. This is where an encrypted base is unlocked and where its alias, display name and failure limit can be changed.

## Discovery of bases {#discovery}

In the main app, **Find bases** searches the usual places (the install folder, the user data folder, `~/xnote`, `~/Documents/xnote`, the `xnote` folder of each removable key) or a folder you pick, one level deep, without following links (256 bases per folder, 15 seconds at most). Nothing is opened or decrypted by a search.
