+++
title = "Import, export et migration"
summary = "Sortir des données, en faire entrer, ou changer le mode d'une base."
section = "guide"
order = 22
keywords = "import export backup migration keepass bitwarden obsidian markdown pdf zip 7z sauvegarde"
+++

## Export {#export}

Les formats dépendent du mode : xnote, JSON, sauvegarde chiffrée, Markdown, HTML, PDF, Obsidian, KeePass, Bitwarden, 1Password, Proton Pass, CSV, GraphML, GEXF et une forme compacte pour une IA. Le résultat est un fichier simple, zip, 7z, tar.gz ou tar.zst ; avec une phrase de passe, il est en AES-256 ou scellé.

> [!WARNING]
> Un export sans phrase de passe est en clair, quel que soit le niveau de la base.

## Import {#import}

xnote reconnaît l'archive et le format, montre d'abord les conflits, puis garde, remplace ou renomme.

## Migration {#migration}

Changer de mode entre deux bases montre ce qui est perdu, demande confirmation et fait d'abord une sauvegarde chiffrée.
