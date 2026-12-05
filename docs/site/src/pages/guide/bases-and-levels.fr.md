+++
title = "Bases et niveaux"
summary = "Le sélecteur de bases, les niveaux Ouvert, Chiffré et Restreint, créer une base scellée, la déverrouiller et la verrouiller."
keywords = "bases sélecteur niveaux ouvert chiffré sensible restreint scellée créer alias nom affiché phrase de passe déverrouiller verrouiller lecture seule notebook profiler vault"
+++

## Le sélecteur {#picker}

xnote liste les bases trouvées à côté du binaire et dans le dossier d'installation sans en ouvrir aucune. Chacune montre son nom (le nom affiché s'il existe, sinon son alias), son mode, son niveau, et si elle est verrouillée, ouverte ou en lecture seule. Une base que l'application principale ne peut pas ouvrir (niveau au-dessus d'Ouvert) est signalée : ouvrez-la avec le rôle qui l'accepte.

## Le dossier d'installation {#folder}

Le sélecteur regarde dans le dossier d'installation : `--bases-dir <dossier>` s'il est donné, sinon un dossier `bases` à côté du binaire s'il existe, sinon `$XDG_DATA_HOME/xnote/bases` (`~/.local/share/xnote/bases`) sous Linux ou `%LOCALAPPDATA%\xnote\bases` sous Windows. Il liste aussi les bases à côté du binaire. Sans base ouverte, xnote démarre sur le sélecteur.

## Niveaux {#levels}

Un niveau est deux interrupteurs, *chiffré* et *sensible*.

| Niveau | Chiffré | Sensible | Stockée comme | Ce que cela veut dire |
|---|---|---|---|---|
| Ouvert | non | non | un dossier avec un fichier SQLite | lisible par qui a le dossier |
| Chiffré | oui | non | un fichier scellé `base.xnote` | la phrase de passe est nécessaire pour lire |
| Sensible seul | non | oui | un dossier | durcissement mémoire et effacements, rien à déverrouiller |
| Restreint | oui | oui | un fichier scellé | chiffrée, en RAM verrouillée seulement, effacée à chaque déclencheur |

Une base sensible n'écrit rien dans le stockage du navigateur, est servie en `no-store`, et est effacée sur panique, perte du battement, inactivité, veille, verrouillage d'écran ou support débranché ([Verrou, panique et protections](page:lock-and-panic#triggers)). Le mode limite le niveau :

| Mode | Niveaux acceptés |
|---|---|
| Notebook | Ouvert seulement |
| Vault | chiffré au moins |
| Profiler | tous les niveaux |

Le mode et le niveau sont fixés à la création : l'interface ne propose aucun changement de niveau ensuite.

## Créer une base scellée {#create}

Choisissez le mode, puis un préréglage (Ouvert, Restreint ou Personnalisé avec les deux interrupteurs) et les options :

- **Nom et alias** : le vrai nom reste chiffré. La liste montre un alias tiré d'un thème (animaux, objets, plantes, minéraux) : `Otter`, puis `Otter (2)` pour un doublon. Un nom affiché en clair est possible, mais seulement après avoir reconnu que quiconque a le fichier peut le lire.
- **Phrase de passe** : saisie deux fois, de 1 à 1024 octets. Elle n'est jamais gardée dans une chaîne : elle va dans un tampon verrouillé, mis à zéro après usage.
- **Phrase de contrainte** (facultative) : voir [Contrainte et autodestruction](page:lock-and-panic#duress).
- **Échecs avant autodestruction** : de 1 à 50, 5 par défaut, 0 pour aucune.

La nouvelle base est créée déjà déverrouillée, dans un dossier aléatoire nommé `b-` et 12 chiffres hexadécimaux pour que le nom du dossier ne révèle rien.

> [!NOTE]
> Argon2id coûte environ 64 Mio de mémoire et un moment de CPU : un déverrouillage ou une création prend une seconde ou plus, volontairement. Une seule dérivation à la fois.

## Ouvrir une base {#open}

Une base Ouverte n'a rien à déverrouiller : le sélecteur propose de l'ouvrir, aussi en lecture seule (`POST /bases/{b}/open`, toute écriture est alors refusée). Une base chiffrée répond 409 `install.sealed` : utilisez le déverrouillage. Une base Ouverte reste ouverte jusqu'à la fin de l'application, et Verrouiller dessus répond 409 `install.not_sealed`.

## Déverrouiller et verrouiller {#unlock}

Le déverrouillage (bases scellées) demande la phrase de passe et peut ouvrir la base en lecture seule (toute écriture est alors refusée). Une mauvaise phrase montre les essais restants ; à zéro la base est détruite et disparaît du sélecteur. Verrouiller enregistre la base, met à zéro tous les secrets et revient au sélecteur ; la page oublie ses données.

> [!WARNING]
> Le déverrouillage et le verrou concernent les bases scellées. Un verrou qui ne peut pas enregistrer verrouille quand même : les écritures depuis le dernier enregistrement (250 ms au plus, un enregistrement suit chaque validation) sont perdues.
