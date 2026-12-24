+++
title = "Import, export and migration"
summary = "Take data out, bring data in, or change the mode of a base."
section = "guide"
order = 22
keywords = "import export backup migration keepass bitwarden obsidian markdown pdf zip 7z sauvegarde"
+++

## Export {#export}

The formats depend on the mode: xnote, JSON, encrypted backup, Markdown, HTML, PDF, Obsidian, KeePass, Bitwarden, 1Password, Proton Pass, CSV, GraphML, GEXF and a compact form for an AI. The result is a plain file, zip, 7z, tar.gz or tar.zst; with a passphrase it is AES-256 or a sealed file.

> [!WARNING]
> An export without a passphrase is in clear, whatever the level of the base.

## Import {#import}

xnote detects the archive and the format, shows the conflicts first, then keeps, replaces or renames.

## Migration {#migration}

Changing the mode between two bases shows what is lost, asks for confirmation and takes an encrypted backup first.
