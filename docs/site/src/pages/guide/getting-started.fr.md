+++
title = "Premiers pas"
summary = "Installer xnote depuis ses paquets ou ses sources, puis le lancer."
keywords = "installer installation dnf apt pacman paquets premier lancement build cmake aide verbose"
+++

xnote est un seul binaire, `xnote` : l'installer depuis les paquets ou le compiler depuis les sources.

> [!PLANNED]
> Ce que fait xnote n'est pas encore défini : cette version est le squelette du projet (build, tests, paquets, CI/CD et ce site). Les pages de ses fonctions arrivent avec elles.

## Installer depuis les paquets {#packages}

Les paquets sont en RPM (Fedora), DEB (Debian / Ubuntu) et Arch (pacman), signés avec la clé `RPM-GPG-KEY-tsukini` et publiés sur la branche `gh-pages`. Le `setup.sh` du dépôt ajoute ce dépôt de paquets et sa clé au gestionnaire de paquets du système :

```bash "Terminal"
curl -fsSL https://raw.githubusercontent.com/TsukiNi22/xnote/main/setup.sh | bash -s
sudo dnf install xnote          # ou : sudo apt install xnote / sudo pacman -S xnote
```

| Argument | Effet |
|---|---|
| `--install` | installe aussi le paquet (par défaut seulement le dépôt et la clé) |
| `--pre` | choisit le paquet de pré-version `xnote-pre` |
| `--windows` | choisit les paquets Windows `mingw64-xnote` (rpm / deb seulement) |
| `--no-sudo` | sans `sudo` (le script doit déjà tourner en root) |

Les variantes des paquets sont dans [Paquets](page:packages#packages).

## Compiler depuis les sources {#sources}

| Besoin | Version |
|---|---|
| `clang++` / `cmake` | C++20 / `>= 3.20` |
| `python3` | `>= 3.8` |
| [libutils](https://github.com/TsukiNi22/libutils) | `5.x` (`>= 5.0.0`) |

```bash "Terminal"
git clone https://github.com/TsukiNi22/xnote.git
cd xnote
cmake -S . -B build -DCMAKE_BUILD_TYPE=Optimized
cmake --build build --parallel $(nproc)                       # ./xnote à la racine
sudo cmake --build build --target install --parallel $(nproc) # /usr/local/bin/xnote
```

Le build Windows est dans [Développement](page:development#windows).

## Premier lancement {#run}

```bash "Terminal"
xnote --help
xnote -v debug
```

| Option | Effet |
|---|---|
| `-h`, `-help`, `--help` | affiche l'aide et quitte |
| `-v`, `--verbose <niveau>` | niveau de détail : `none`, `basic` (défaut), `advanced` ou `debug` |
| `VERBOSE` (environnement) | comme `--verbose` |
