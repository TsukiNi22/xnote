+++
title = "Format d'une base scellée"
summary = "Résumé du fichier d'une base scellée (format version 1) : disposition, emplacements, régions, compteur, ce que révèle une copie."
keywords = "scellée format base.xnote disposition emplacement région argon2id aes-256-gcm hkdf enveloppe padme compteur vérification en-tête contrainte modèle de menace"
+++

Spécification complète : [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 4 « Sealed base ». Format version 1, entiers en gros-boutiste.

## Disposition {#layout}

| Partie | Contenu |
|---|---|
| Magic, version | `XNOTE\0`, `1` |
| Compteur | deux enregistrements de 16 octets A et B : `seq`, `failures`, un contrôle |
| Partie liante | identifiant de fichier (aléatoire), sel et paramètres Argon2id, mode, niveau : écrite une fois, authentifiée |
| Partie en clair | `maxFailures` (0 à 50), alias, nom affiché : lisibles sans la phrase de passe |
| Emplacements | deux emplacements de 76 octets : nonce, AES-256-GCM du clair de 48 octets, tag |
| Contrôle d'en-tête | 16 octets de HKDF-SHA-512 sur l'en-tête : un contrôle de dommage sans clé |
| Régions | deux régions : sel de sauvegarde (16) puis une enveloppe par blocs de 1 Mio |

## Clés et scellement {#keys}

- La phrase de passe passe par Argon2id (RFC 9106, 64 Mio, 3 passes, 4 voies par défaut) pour donner la clé d'un emplacement. Les deux emplacements sont toujours essayés, avec une seule dérivation.
- Un emplacement contient la clé de données de 256 bits de sa région et un indicateur (`wipe`). L'emplacement `i` n'ouvre que la région `i`.
- Chaque sauvegarde tire un nouveau sel et scelle la région sous `HKDF(clé de données, sel)` : les nonces aléatoires de 96 bits ne s'accumulent jamais sous une même clé.
- Emplacements et régions sont liés au fichier (magic, version, identifiant, sel, paramètres, mode, niveau) par leur AAD : déplacés dans un autre fichier ou échangés, ils échouent sur leur tag.
- Une région ne contient que l'image SQLite (`sqlite3_serialize`), complétée par Padme à une taille qui fuit `O(log log N)` bits (1 Mio au moins, 12 % de surcoût au plus), 1 Gio au plus.
- L'en-tête est vérifié avant toute dérivation de clé et avant le compteur : un fichier abîmé ne brûle jamais un essai.

## Compteur et destruction {#counter}

Le compteur est écrit et vidé sur disque avant la dérivation ; une écriture interrompue laisse valide l'enregistrement précédent. À la limite, les deux emplacements sont écrasés sur place dans `base.xnote`, `base.prev` et `base.xnote.tmp`, puis les fichiers et le dossier sont supprimés. Une destruction interrompue se termine à l'essai suivant sans dérivation.

## Contrainte {#duress}

La vraie base prend l'emplacement et la région `r` (aléatoire). L'autre emplacement contient la clé de contrainte, avec l'indicateur `wipe` ou non, et sa région est une base vide du même mode (`decoy` ou `wipe`) ; sans contrainte les deux sont des octets aléatoires de mêmes tailles. Voir le [guide](page:lock-and-panic#duress).

## Ce que révèle une copie {#reveals}

Sans phrase de passe : que c'est une base xnote scellée, son mode, son niveau, son alias, son nom affiché, `maxFailures`, le nombre d'échecs, les paramètres Argon2id et la taille de chaque région (à 12 % près). Pas s'il existe une phrase de contrainte, quel emplacement est le vrai, le nom, le propriétaire, les dates ni les enregistrements. Deux copies prises à des moments différents montrent quelle région a changé. Voir [Limites connues](page:known-limits#limits).
