+++
title = "Install a base"
summary = "The install wizard of the main app: put xnote and a new base on a folder or a removable key, with the mode, level, alias, passphrase, duress and failure limit."
section = "guide"
order = 4
keywords = "install wizard folder removable key usb portable binaries linux windows mode level alias display name passphrase duress failures progress launch"
+++

The wizard is the first screen of the [main app](page:roles#main). It copies xnote and creates a base in a folder you choose, so the result can be carried and launched anywhere.

## The steps {#steps}

| Step | What you choose |
|---|---|
| Target | a folder (`~/xnote`, `~/Documents/xnote`, the user data folder or any absolute path) or a removable key (listed with its label, file system and free space; the base goes in `<key>/xnote`) |
| System | the Linux binary `xnote`, the Windows binary `xnote.exe` or both; a system whose binary is missing from the package is disabled |
| Mode and level | the mode (Notebook, Profiler, Vault), then Open, Encrypted, Sensitive or Restricted with the [rules of each mode](page:bases-and-levels#levels) |
| Name | a generated alias (`Otter`), or a display name in clear text after you acknowledge the warning |
| Secrets | the passphrase twice (encrypted levels), an optional duress passphrase with its action (`decoy` or `wipe`), and the failures before self-destruct (0 to 50, 5 by default) |
| Summary | everything is checked again by the server before anything is written |

The passphrase is read into a buffer that is zeroed once it is sent; it is never kept in the page.

## What is written {#layout}

```text
<target>/xnote            Linux binary
<target>/xnote.exe        Windows binary
<target>/bases/<id>/      the new base
```

The bases live in `<target>/bases/`, so the copy of xnote started from `<target>` finds them. Each binary is copied to a `.part` file, flushed and renamed; one already there is kept unless you ask to overwrite. A failed install removes what it wrote. One install runs at a time.

The progress bar follows the real stages (`folder`, `linux`, `windows`, `base`, `key`, `sync`); `key` is the slow Argon2id derivation of an encrypted base. The base is closed as soon as it is written: **Launch** starts the new copy from the target (its own window, its own port), where you unlock it. The main app keeps running until you close it.

## Checks {#checks}

The target step already warns about a folder that holds bases (`exists`), binaries that are kept, little free space and a slow key file system. A target that is not on a listed removable drive, not writable or not absolute is refused.

> [!NOTE]
> Only the last install job is kept until the app ends. Details of the routes: [Install API](page:install-api#routes).
