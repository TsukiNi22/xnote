+++
title = "Verrou, panique et protections"
summary = "Le verrou, la touche de panique, les déclencheurs d'effacement d'une base sensible, le compteur d'échecs, l'autodestruction et la phrase de contrainte."
keywords = "verrou panique esc effacement battement inactivité veille hibernation verrouillage écran débranché compteur échecs autodestruction contrainte leurre sensible neutre"
+++

## Verrou {#lock}

Le bouton Verrouiller de la barre de garde enregistre la base, met ses secrets à zéro et revient au sélecteur. L'inactivité peut verrouiller au lieu d'effacer si c'est réglé ainsi. Voir [Bases et niveaux](page:bases-and-levels#unlock).

## Panique {#panic}

Appuyez trois fois sur `Esc` en 1,2 seconde (ou appelez `POST /api/v1/panic`). xnote efface aussitôt :

1. chaque page ouverte devient blanche (événement SSE `wipe`) ;
2. chaque base sensible déverrouillée est mise à zéro **sans enregistrement final** (les 250 dernières ms d'écritures sont perdues) ;
3. les cookies de session sont révoqués : l'API répond 401 jusqu'au prochain lancement de xnote, et un nouveau ticket de lancement n'est jamais accepté ;
4. l'application se ferme 2 secondes plus tard, après que la page a chargé `/neutral`, une page blanche qui vide le cache et le stockage du navigateur.

## Déclencheurs {#triggers}

Tant qu'une base sensible est déverrouillée, ceux-ci lancent aussi l'effacement (ou le verrou pour l'inactivité), sans requête de la page :

| Déclencheur | Se produit quand |
|---|---|
| Battement | aucun `POST /heartbeat` pendant 20 s (la page en envoie un toutes les 5 s depuis un Web Worker) ; la page s'efface elle-même après 2 battements ratés ou 35 s sans événement |
| Inactivité | 15 minutes sans requête de la page hors battements |
| Veille, hibernation | la machine a été suspendue (l'horloge de démarrage a pris plus de 5 s d'avance sur l'horloge monotone) |
| Verrouillage d'écran | la session passe de déverrouillée à verrouillée (logind sous Linux, le bureau de saisie sous Windows) |
| Support débranché | le dossier de la base a disparu ou est sur un autre périphérique |
| Signal | `SIGINT` ou `SIGTERM` |

Un serveur perdu n'est jamais reconnecté seul : relancez xnote et déverrouillez de nouveau.

## Compteur d'échecs et autodestruction {#counter}

Le compteur de mauvaises phrases est écrit et vidé sur disque **avant** la dérivation de clé : couper le courant pendant un essai ne donne donc pas d'essai gratuit. À la limite (5 par défaut), les deux emplacements de clé du fichier et de ses copies dans le dossier (`base.prev`, le fichier temporaire) sont écrasés, puis les fichiers et le dossier sont supprimés ; la réponse est `410 install.base_destroyed`. Avec une limite de 0 il n'y a pas d'autodestruction et le compteur est au mieux, donc une base sur un support en lecture seule s'ouvre quand même.

> [!WARNING]
> Le compteur arrête les essais **via xnote**. Il n'est pas authentifié : qui peut écrire le fichier peut le remettre à zéro, et une copie du fichier n'a pas de compteur. Contre une copie hors ligne, seules la force de la phrase de passe et le coût d'Argon2id vous protègent.

## Phrase de contrainte {#duress}

Une seconde phrase facultative qui ouvre autre chose, avec la même réponse, le même délai et aucun indicateur :

| Action | Effet |
|---|---|
| `decoy` | ouvre une autre base du même mode qui ne sait rien de la vraie |
| `wipe` | détruit l'emplacement réel, re-scelle le sien comme une base ordinaire dans la même écriture qu'un vrai déverrouillage, puis ouvre une base vide |

Sans phrase de contrainte, le second emplacement et la seconde région sont des octets aléatoires de mêmes tailles : le fichier ne dit pas s'il y en a une.

> [!WARNING]
> Un leurre n'est crédible que s'il est rempli et utilisé comme une vraie base. Un leurre vide raconte sa propre histoire. Le détenteur d'une phrase `wipe` peut aussi lire son indicateur hors ligne.

Autres limites : [Limites connues](page:known-limits#limits).
