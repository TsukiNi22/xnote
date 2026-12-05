+++
title = "Format des fichiers"
summary = "Comment un fichier est stocké dans une base : le dossier, l'enveloppe d'une base scellée, les clés par fichier, l'accès aléatoire, le remplissage Padme et les effacements."
keywords = "blob format enveloppe aead hkdf clé dédoublonnage hmac padme remplissage enregistrements 1 Mio range accès aléatoire table blobs effacement écrasement orphelins balayage"
+++

La spécification complète est la section 4 d'ARCHITECTURE, « Blobs ». Cette page la résume.

## Disposition {#layout}

Les fichiers sont dans `<dossier de la base>/blobs/<id>`, l'id étant 32 caractères hexadécimaux. Une table `blobs` (migration 2) a une ligne par fichier : sa taille, son type et son empreinte. Les 4096 premiers octets sont examinés pour trouver le type ; le fichier est limité à 4 Gio.

| Base | Contenu du fichier | Clé de dédoublonnage |
|---|---|---|
| Open | les octets en clair | SHA-256 |
| Scellée | une enveloppe des octets stockés | HMAC-SHA-256 sous une clé dérivée de la base |

## Enveloppe scellée {#envelope}

- Un identifiant de flux de 16 octets, puis des enregistrements de 1 Mio (le dernier contient 0 à 1 Mio ; un fichier vide est un enregistrement vide). Chaque enregistrement est authentifié par AES-256-GCM.
- Clés : HKDF-SHA-512 donne une clé racine des fichiers et une clé de dédoublonnage à partir de la clé de données de la région ouverte, puis une clé par fichier à partir de son id. La région leurre a une autre clé de données : ses fichiers ne s'ouvrent jamais avec les clés des vrais.
- Les données additionnelles de chaque enregistrement lient `xnote/blob/v1`, l'id, l'identifiant de flux, l'index de l'enregistrement et un indicateur de dernier. Un enregistrement renommé, réordonné, échangé ou tronqué échoue à son étiquette et la réponse est coupée : rien de non authentifié n'est jamais envoyé.
- Un téléchargement déchiffre un enregistrement à la fois en mémoire verrouillée. Un `Range` n'ouvre que les enregistrements qu'il couvre : audio et vidéo se déplacent sans lecture complète.
- L'envoi écrit du chiffré à mesure que le corps arrive ; aucun fichier temporaire en clair, jamais le fichier entier en RAM.

## Remplissage {#padding}

Une base restreinte (niveau 3) complète chaque fichier avec Padme, 12 % de plus au plus, avec des octets nuls dans l'enveloppe. La ligne garde la vraie taille ; les plages n'atteignent jamais le remplissage. Une base chiffrée (niveau 1) ne remplit pas : la taille du fichier est la taille en clair plus 28 octets par Mio.

## Effacements {#wipes}

- Supprimer sur une base chiffrée ou sensible écrase le fichier une fois, puis le retire.
- À l'ouverture, les fichiers qu'aucune ligne ne nomme sont balayés.
- Une réponse de contrainte `wipe` renomme le dossier, en crée un vide et écrase puis retire l'ancien en arrière-plan.
- Un verrouillage ou une panique efface les deux clés et arrête tout téléchargement en cours à l'enregistrement suivant.
