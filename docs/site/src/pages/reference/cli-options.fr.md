+++
title = "Ligne de commande"
summary = "Toutes les commandes et options de xnote : rôles, --window, --tty, --bases-dir, --port, --heartbeat-ttl et le dossier d'installation."
keywords = "ligne de commande options drapeaux --window --tty --bases-dir --no-window --port --heartbeat-ttl --demo --web-dir serve version licences"
+++

## Commandes {#commands}

| Commande | Effet |
|---|---|
| `xnote` | l'application : le [rôle](page:roles#choice) décide du premier écran (assistant ou sélecteur) |
| `xnote <dossier>` | ouvre un dossier de base ; un dossier absent ou vide devient une nouvelle base Notebook |
| `xnote --demo` | une base Notebook temporaire de fausses données, supprimée à la sortie |
| `xnote serve [<dossier>]` | le serveur local seul, sans fenêtre |
| `xnote --tty` | l'[interface terminal](page:terminal-ui#screens) |
| `xnote --version`, `--licenses` | la version ; le code tiers et ses licences |

## Options {#options}

| Option | Défaut | Effet |
|---|---|---|
| `--window <moteur>` | `auto` | `auto`, `webview`, `app`, `browser` ou `none` : voir [la fenêtre de l'application](page:window#backends) ; un moteur forcé qui manque est une erreur, un `browser` forcé pour une base sensible est refusé |
| `--no-window` | non | comme `--window none` : affiche l'adresse de lancement et attend Ctrl+C ou SIGTERM |
| `--tty` | non | l'interface terminal ; demande un terminal |
| `-p`, `--port <port>` | `0` | port du serveur, `0` en choisit un au hasard |
| `--bases-dir <dossier>` | voir ci-dessous | le dossier d'installation du sélecteur ; fait du lancement un lanceur |
| `--heartbeat-ttl <s>` | `20` | secondes sans battement de la page avant l'effacement d'une base sensible, 2 à 600 |
| `--web-dir <dossier>` | embarquée | sert l'interface web depuis un dossier (développement) |
| `-v`, `--verbose <niveau>` | `basic` | `none`, `basic`, `advanced` ou `debug` |
| `-h`, `--help` | | l'aide générée |

## Le dossier d'installation {#folder}

`--bases-dir`, sinon un dossier `bases` à côté du binaire, sinon `$XDG_DATA_HOME/xnote/bases` (`%LOCALAPPDATA%\xnote\bases` sous Windows). Seuls les deux premiers font un lanceur.
