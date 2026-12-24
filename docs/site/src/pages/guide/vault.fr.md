+++
title = "Coffre"
summary = "Les secrets d'une base chiffrée : entrées, codes TOTP, générateur et audit."
section = "guide"
order = 20
keywords = "vault password totp ssh gpg seed card wifi generator audit reveal coffre mot de passe"
+++

## Entrées {#entries}

Une base Coffre est toujours chiffrée. Elle contient des comptes, TOTP, clés d'API, documents, clés SSH et GPG, phrases de récupération, cartes, réseaux Wi-Fi et notes, chacun avec ses contrôles.

Un secret ne sort jamais du serveur dans une liste, une lecture, la réponse d'une écriture ou une révision : la page le demande par **révéler**, seulement quand vous l'affichez ou le copiez.

## Codes, robustesse et audit {#audit}

Les codes TOTP suivent la RFC 6238. L'audit signale les mots de passe faibles ou réutilisés, les entrées expirées et celles à renouveler.

## Générateur {#generator}

Le serveur tire les mots de passe, phrases de passe, jetons, clés SSH avec phrase de passe (Ed25519, RSA 3072 / 4096, ECDSA P-256) et chaînes de hachage (SHA-2, SHA-3, BLAKE2b, BLAKE3).
