+++
title = "Réglages d'une base"
summary = "Renommer une base (alias, nom affiché) et changer sa limite d'échecs : le verrou des réglages et quand les champs sont modifiables."
keywords = "réglages verrou renommer alias nom affiché échecs autodestruction modifiable lanceur déverrouillé lecture seule"
+++

## Ce qui peut changer {#settings}

Par base scellée : l'**alias**, le **nom affiché** et les **échecs avant autodestruction** (0 à 50, 0 veut dire aucun). Le niveau, le mode et le vrai nom ne changent jamais.

## Le verrou des réglages {#lock}

Les champs ne sont modifiables que depuis le [lanceur](page:roles#launcher), avec la base déverrouillée dans cette session. Sinon ils s'affichent en lecture seule avec la raison :

| Raison | Sens |
|---|---|
| `main_role` | l'application principale ne fait que découvrir les bases et ne les modifie jamais |
| `base_locked` | déverrouillez d'abord la base (la demande de phrase habituelle ; il n'y a pas de phrase séparée pour les réglages) |
| `read_only` | la base a été ouverte en lecture seule |
| `not_sealed` | une base Ouverte n'a pas ces réglages |

## Règles {#rules}

- Un alias fait 1 à 48 caractères autorisés et doit être libre dans l'installation (la création ajoute `(2)`, un renommage jamais : `install.alias_taken`).
- Un nom affiché est stocké en clair dans le listing : il demande l'accord sur l'avertissement ; le retirer revient à l'alias.
- Le changement s'écrit à la prochaine sauvegarde, sous 250 ms, et le sélecteur le montre aussitôt.
