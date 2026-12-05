+++
title = "Garde : effacement et déclencheurs"
summary = "L'unique point d'entrée de l'effacement, son ordre fixe, et les déclencheurs armés tant qu'une base sensible est déverrouillée."
keywords = "garde effacement panique verrou battement inactivité veille verrouillage écran débranchement signal déclencheurs neutre durcissement core dump"
+++

Source : [GUARD.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/GUARD.md).

## Effacement {#wipe}

Un seul point d'entrée, exécuté une fois quel que soit le nombre d'appelants (un second attend et reçoit la même réponse). Ordre fixe :

| Étape | Fait |
|---|---|
| 1. annonce | SSE `wipe {}` à chaque flux : les pages deviennent blanches d'abord |
| 2. zéro | chaque base scellée ou sensible déverrouillée mise à zéro et fermée, sans enregistrement final |
| 3. révocation | cookies de session et ticket supprimés ; 401 jusqu'au prochain lancement |
| 4. fermeture | l'application se termine 2 s plus tard, pour que la page charge `/neutral` |

Une étape qui lève est ignorée et comptée ; les suivantes s'exécutent quand même. Un verrou n'attend jamais un effacement en cours et ne fait rien après.

## Déclencheurs {#triggers}

Armés tant qu'au moins une base sensible est déverrouillée, désarmés quand la dernière est verrouillée, vérifiés chaque seconde.

| Déclencheur | Se produit quand |
|---|---|
| heartbeat | aucun `POST /heartbeat` pendant 20 s (le déverrouillage compte comme un battement) |
| idle | aucune requête hors battements pendant 15 min (effacement, ou verrou) |
| sleep | le temps suspendu (horloge de démarrage moins horloge monotone) a grandi de 5 s entre deux contrôles |
| screen lock | la session passe de déverrouillée à verrouillée (logind `LockedHint`, chargé à l'exécution ; le bureau de saisie sous Windows) |
| unplug | le dossier de la base a disparu ou est sur un autre périphérique |
| panic | `POST /panic` |
| signal | `SIGINT` ou `SIGTERM` tant qu'une base sensible est déverrouillée |

## Durcissement {#hardening}

Au démarrage chaque rôle désactive les core dumps, les rapports d'erreur et le ptrace par le même utilisateur, et relève la limite de verrouillage à son maximum. Les secrets vivent dans `crypto::SecureBuffer` : pages verrouillées, hors des core dumps, mises à zéro à la libération.
