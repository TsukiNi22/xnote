+++
title = "Premiers pas"
summary = "Installer xnote depuis ses paquets ou ses sources, puis le lancer."
keywords = "installer installation dnf apt pacman paquets premier lancement build cmake aide verbose"
+++

xnote est un seul binaire, `xnote` : l'installer depuis les paquets ou le compiler depuis les sources.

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

Chaque paquet porte les binaires Linux et Windows pour l'assistant. Les variantes des paquets sont dans [Paquets](page:packages#packages).

## Windows {#windows}

x86_64, Windows 10 1903 ou plus récent, depuis les fichiers d'une release :

| Fichier | Usage |
|---|---|
| `xnote-windows-x64-setup.exe` | installateur (administrateur) : `Program Files\xnote`, menu Démarrer, *Ajout/suppression de programmes* ; `/S` en silencieux |
| `xnote-windows-x64.zip` | portable : extraire et lancer `xnote.exe` ; `install.ps1 -Name xnote` l'installe pour un utilisateur (`-Uninstall` le retire) |

Les fichiers ne sont pas signés : SmartScreen affiche *Windows a protégé votre ordinateur*. *Informations complémentaires*, puis *Exécuter quand même*. La désinstallation garde les bases, réglages et outils (`%LOCALAPPDATA%\xnote`). La fenêtre demande le runtime WebView2 (inclus dans Windows 11), sinon Edge `--app`, sinon le navigateur.

| Différent sous Windows | Comportement |
|---|---|
| base sensible dans une fenêtre `--app` Edge / Chromium | refusée avec un message : WebView2 ou `--tty` |
| outils OSINT lancés par xnote | ils tournent dans le dossier courant et le dossier temporaire de xnote, pas dans un dossier privé |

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
xnote --demo
```

xnote démarre son [serveur local](page:local-server#listen), ouvre l'interface dans [sa fenêtre](page:window#backends) (le navigateur par défaut seulement pour une base simple) et s'arrête à la fermeture de la fenêtre, sur Ctrl+C ou sur SIGTERM. `--demo` ouvre une base générée de fausses données : rien n'est écrit dans vos propres bases.

| Commande | Effet |
|---|---|
| `xnote <dossier>` | l'application : ouvre un dossier de base ; un dossier absent ou vide devient une nouvelle base Notebook à son nom, un dossier contenant d'autres fichiers est refusé (`storage.base_not_found`) |
| `xnote` | l'application : l'[application principale](page:roles#main) avec l'[assistant d'installation](page:install-wizard#steps) quand aucune base n'est autour, sinon le sélecteur du [dossier d'installation](page:bases-and-levels#folder) |
| `xnote --demo` | l'application sur une base Notebook temporaire de fausses données, supprimée à la sortie (pas avec un dossier) |
| `xnote <dossier> --no-window` | affiche l'adresse de lancement au lieu d'ouvrir une fenêtre |
| `xnote --tty` | l'[interface terminal](page:terminal-ui#screens) |
| `xnote serve <dossier>` | le serveur local seul, sans fenêtre |
| `xnote --web-dir <dossier>` | sert l'interface depuis un dossier à chaque requête (développement) |
| `xnote --version`, `--licenses` | la version ; le code tiers et ses licences |

| Option | Effet |
|---|---|
| `-p`, `--port <port>` | port du serveur, `0` (défaut) en choisit un au hasard |
| `--window <moteur>` | `auto` (défaut), `webview`, `app`, `browser` ou `none` |
| `--tty` | interface terminal |
| `--bases-dir <dossier>` | le dossier d'installation où le sélecteur cherche les bases et crée les nouvelles |
| `--heartbeat-ttl <s>` | secondes sans battement de la page avant l'effacement d'une base sensible, 2 à 600, `20` par défaut |
| `-v`, `--verbose <niveau>` | `none`, `basic` (défaut), `advanced` ou `debug` |
| `-h`, `--help` | affiche l'aide et quitte |

> [!WARNING]
> L'adresse de lancement contient un ticket qui ne marche qu'une fois, pendant 30 secondes. Ouvrez-la sur la même machine ; un second usage est refusé.

> [!NOTE]
> Sans dossier et sans `--demo`, xnote démarre sur le sélecteur de bases : créer une base, en déverrouiller ou en ouvrir une. `xnote <dossier chiffré>` ajoute ce dossier au sélecteur où qu'il soit, sélectionne la base et demande sa phrase de passe. Ctrl+C et SIGTERM arrêtent xnote proprement (code 0).

> [!NOTE]
> Le Notebook fonctionne de bout en bout. Les écrans Profiler et Vault montrent des données de démonstration jusqu'à leurs jalons ([feuille de route](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ROADMAP.md)).
