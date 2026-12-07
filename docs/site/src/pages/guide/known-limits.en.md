+++
title = "Known limits"
summary = "What a sealed or sensitive base does not protect against: locked memory, swap, flash and snapshots, offline copies, decoys."
section = "guide"
order = 15
keywords = "limits known swap mlock memlock rlimit ssd flash wear btrfs snapshot copy-on-write offline counter decoy socket buffer threat model"
+++

A sealed base protects the content against anyone holding the file without the passphrase, and against guessing through xnote. It does not protect a machine that is already compromised (keylogger, root). The limits below are honest ones; the first three can be reduced by your setup.

## Limits {#limits}

| Limit | What happens | What to do |
|---|---|---|
| Locked memory | secrets stay out of the swap only within `RLIMIT_MEMLOCK` (often 8 MiB on desktops, 64 KiB in containers; the minimum working set on Windows). Past it they are still zeroed and kept out of core dumps but may be swapped out | raise the limit (`ulimit -l`, `LimitMEMLOCK=`, `/etc/security/limits.conf`) for a large base |
| Swap | the SQLite memory of a sealed base is wiped on free but not locked; zram on Fedora is RAM only, a disk swap shows old pages | use zram or an encrypted swap |
| Socket buffer | the HTTP library reads the first bytes of a request, a passphrase included, through a 4 KiB buffer (heap) freed with the connection without zeroing; its 16 KiB stack buffer is overwritten right after the read | none; it lives for the length of a request |
| Flash, SSD | wear leveling keeps old blocks, so overwritten slot bytes can survive a self-destruct or a duress wipe | they still need the passphrase and the Argon2id cost; use a full-disk encryption |
| Copy-on-write file systems, snapshots | btrfs, ZFS, APFS, snapshots and backups keep the earlier file after a destroy or a duress wipe | same, and keep bases off snapshotted volumes |
| Offline copy | the failure counter is not authenticated and a copy has none: it stops guessing through xnote only | a long passphrase; the Argon2id cost does the rest |
| Two copies | two copies of the file taken at different times show which region changed | keep copies out of reach |
| Sensitive Open base | an Open base of level 2 is sensitive (hardened memory, wipes) but **not encrypted**: its folder is readable by anyone | use level 3 (Restricted) when the file itself must be protected |
| Open base lock | an Open base stays open until the app ends and its Lock answers 409; only panic or exit closes it | quit the app |
| Decoy | credible only when filled and used like a real base | fill it and open it from time to time |
| Windows | only a real Windows can confirm the WebView2 window, Edge `--app`, the job-object kill at exit, the console close, logoff and shutdown events, and the breakaway of the wizard launch; they are checked under wine only | report what you see on Windows |
| WebView2 loader | `WebView2Loader.dll` is a file next to `xnote.exe` (no built-in loader); without it or without the Evergreen runtime the Windows app uses Edge `--app`, then the browser | keep the DLL with `xnote.exe` (the packages and the wizard do) |
| No window backend | with no webview and no Chromium / Edge, a sensitive base gets no window: xnote opens the terminal UI when on a terminal, else prints the address, and never uses the default browser (it keeps traces) | install WebKitGTK or a Chromium |
| Browser window | a browser opened on an install of only Open bases stays open if a sealed base is then created from the picker | close it, and open the sealed base in a window or the terminal |
| Second launch | only a webview or an `--app` window can be raised; with the browser or the terminal the second launch says to switch to the running copy; an empty `.lock` file stays after exit | switch to the running copy |
| Search index being built | after the upgrade of a big base, the index fills in the background: until then a search can miss records (the answer says so, with the progress) | wait for the end; it goes on after a restart |
| Terminal UI gaps | no full-text search (the title filter only), no delete, history or links of a page, no stored style or language, and the terminal wizard has no duress passphrase, failure limit or alias at creation | use the web UI for those; the failure limit changes later in the settings |
| Install job | only the last install job is kept until the app ends | read its result before starting another |
| Files in memory | the plain pieces of a file pass through the HTTP library's string buffers (freed without zeroing), and the webview's media pipeline and PDF.js keep decoded content out of reach of xnote's zeroing | lock reloads the page; lock the base when done |
| File traces | the dates of the files are visible; on an encrypted (not restricted) base the exact size shows (plain size plus 28 bytes per MiB); flash, copy-on-write file systems and snapshots keep old blocks after an overwrite or a purge | use a restricted base (padding) and a full-disk encryption |
| Duress and files | the files of the real and the decoy regions sit in one folder, so sizes and dates are visible to someone who knows both passphrases | read the one-time notice before the first upload |

> [!NOTE]
> The page, the browser and the window are outside xnote's reach: a sensitive base writes nothing to the browser storage, but a screenshot, a clipboard manager or the browser itself can still keep what you see.
