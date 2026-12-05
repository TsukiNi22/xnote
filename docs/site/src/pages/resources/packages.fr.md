+++
title = "Paquets"
summary = "Les paquets de xnote, leurs variantes, les paquets Windows et le canal de pré-version."
keywords = "paquets rpm deb arch pacman xnote-op xnote-db xnote-as pre version windows mingw64 gpg"
+++

## Paquets {#packages}

Les mêmes paquets existent en RPM (Fedora), DEB (Debian / Ubuntu) et Arch (pacman, `.pkg.tar.zst`) : mêmes noms, contenu et dépendances. Ils sont signés et publiés sur la branche `gh-pages` ([les installer](page:getting-started#packages)).

| Paquet | Contenu |
|---|---|
| `xnote` | installe le paquet par défaut (`xnote-op`) |
| `xnote-op` | l'exécutable compilé avec les options d'optimisation |
| `xnote-db` | l'exécutable compilé avec les options de debug (debug seulement) |
| `xnote-as` | l'exécutable compilé avec AddressSanitizer (debug seulement) |

> [!WARNING]
> Les trois variantes installent le même `/usr/bin/xnote` : une seule à la fois.

## Les deux binaires {#payload}

Chaque paquet porte le binaire de son système et celui de l'autre, pour que l'[assistant d'installation](page:install-wizard#layout) puisse copier l'un ou l'autre. Ordre de recherche : le dossier du binaire lancé (liens résolus), puis `<lui>/../lib/xnote`, puis `<lui>/payload`.

| Paquet | Binaire du système | Binaire de l'autre système |
|---|---|---|
| Linux (RPM, DEB, Arch) | `<libdir>/xnote/xnote` (`/usr/lib/xnote`, `/usr/lib64/xnote` sous Fedora), `/usr/bin/xnote` en étant un lien | `<libdir>/xnote/xnote.exe` |
| Windows (`mingw64-`) | `<dir>\xnote.exe` | `<dir>\payload\xnote` |

`WebView2Loader.dll` (BSD-3-Clause) est à côté de `xnote.exe` dans les paquets Windows et dans la charge Linux, et l'assistant le copie à côté du `xnote.exe` copié. Construire les paquets télécharge le paquet NuGet `Microsoft.Web.WebView2` épinglé à la configuration (SHA-256 vérifié) ; `-DXNOTE_WEBVIEW2_LOADER=<chemin>` utilise une copie locale de la DLL.

Avec les dépendances statiques (`XNOTE_STATIC_DEPS`) les paquets n'exigent plus `openssl` ; zlib n'est un paquet système que dans ce mode.

## Windows {#windows}

Les mêmes paquets préfixés par `mingw64-` (`mingw64-xnote`...), compilés en croisé avec MinGW-w64 et installés dans le sysroot MinGW (`/usr/x86_64-w64-mingw32/sys-root/mingw` sur Fedora, `/usr/x86_64-w64-mingw32` sur Debian / Ubuntu). Il n'y a pas de variante `-as` : AddressSanitizer n'existe pas avec MinGW.

## Pré-version {#pre}

Chaque paquet a une pré-version nommée `<paquet>-pre`, construite depuis un tag `vX.Y.Z-<suffixe>` ou un commit qui contient `[build]`. Un paquet `-pre` est rendu obsolète par tout paquet stable de la même version ou plus ; seules les 5 dernières versions de chaque `-pre` restent dans le dépôt.

## Téléchargements et liens {#links}

| Lien | Contenu |
|---|---|
| [Releases](https://github.com/TsukiNi22/xnote/releases) | la release GitHub de chaque tag stable, notes tirées du changelog, paquets joints |
| [CHANGELOG.md](https://github.com/TsukiNi22/xnote/blob/main/CHANGELOG.md) | toutes les versions |
| [Graphe du projet](graph.html) | fichiers, classes, appels et tests du dépôt |
