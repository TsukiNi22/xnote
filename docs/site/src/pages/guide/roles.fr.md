+++
title = "Rôles"
summary = "Les trois rôles d'un lancement (application principale, lanceur, serve), comment xnote en choisit un et ce que chacun fait."
keywords = "rôles principale lanceur serve application découverte assistant sélecteur bases-dir demo dossier d'installation à côté du binaire"
+++

xnote choisit son rôle une seule fois, au lancement, et le garde jusqu'à son arrêt. `GET /api/v1/session` le donne sous `appRole`.

## Comment le rôle est choisi {#choice}

1. `xnote serve` est **serve**.
2. **lanceur** quand `--bases-dir` est donné, ou qu'un dossier de base est donné, ou `--demo`, ou que le dossier `bases` à côté du binaire contient au moins une base. Le dossier de données de l'utilisateur ne fait jamais un lanceur.
3. Sinon **principale** : une installation par paquet, ou un binaire sans base autour.

`--tty` ne change pas le rôle.

## Ce que fait chaque rôle {#roles}

| Rôle | Démarre sur | Peut faire |
|---|---|---|
| principale | un accueil avec l'assistant d'installation et la découverte de bases | [installer une base](page:install-wizard#steps) sur un dossier ou une clé, [trouver des bases](#discovery), ouvrir les bases Ouvertes ; ne change jamais les réglages d'une base |
| lanceur | le sélecteur de son installation | créer, déverrouiller, ouvrir et verrouiller les bases de cette installation, changer leurs [réglages](page:base-settings#settings) |
| serve | aucune fenêtre | le serveur local seul |

### L'application principale {#main}

C'est celle qu'un paquet place dans `/usr/bin`. Elle n'ouvre que les bases Ouvertes : une base scellée ou sensible est listée avec un avertissement et sans bouton d'ouverture (l'API répond `install.level_refused`). L'assistant fait exception : il crée une base de tout niveau mais la referme aussitôt.

### Le lanceur {#launcher}

Une copie lancée depuis un dossier d'installation, ou sur une base. C'est ici qu'une base chiffrée se déverrouille et que son alias, son nom affiché et sa limite d'échecs se changent.

## Découverte de bases {#discovery}

Dans l'application principale, **Trouver des bases** cherche dans les lieux habituels (le dossier d'installation, le dossier de données, `~/xnote`, `~/Documents/xnote`, le dossier `xnote` de chaque clé amovible) ou dans un dossier choisi, sur un niveau, sans suivre les liens (256 bases par dossier, 15 secondes au plus). Une recherche n'ouvre ni ne déchiffre rien.
