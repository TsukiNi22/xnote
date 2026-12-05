+++
title = "Base settings"
summary = "Rename a base (alias, display name) and change its failure limit: the settings lock and when the fields are editable."
section = "guide"
order = 8
keywords = "settings lock rename alias display name failures max failures self-destruct editable launcher unlocked read-only"
+++

## What can change {#settings}

Per sealed base: the **alias**, the **display name** and the **failures before self-destruct** (0 to 50, 0 means none). The level, the mode and the real name never change.

## The settings lock {#lock}

The fields are editable only from the [launcher](page:roles#launcher), with the base unlocked in this session. Otherwise they show read-only with the reason:

| Reason | Meaning |
|---|---|
| `main_role` | the main app only discovers bases and never edits them |
| `base_locked` | unlock the base first (the usual passphrase prompt; there is no separate settings passphrase) |
| `read_only` | the base was opened read-only |
| `not_sealed` | an Open base has no such settings |

## Rules {#rules}

- An alias has 1 to 48 allowed characters and must be free in the install (creation adds `(2)`, a rename never does: `install.alias_taken`).
- A display name is stored in clear text in the listing, so it needs the acknowledgement of the warning; removing it returns to the alias.
- The change is written with the next save, within 250 ms, and the picker shows it at once.
