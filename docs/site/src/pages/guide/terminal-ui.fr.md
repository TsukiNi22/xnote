+++
title = "Interface terminal"
summary = "xnote --tty : le sélecteur, le déverrouillage, les pages, les réglages et la panique dans un terminal, ses styles, couleurs, touches et manques."
keywords = "tty terminal interface console touches styles rounded rails powerline plain phosphor couleur no_color souris éditeur visual panique esc"
+++

`xnote --tty` fait tourner les mêmes bases, services et garde que l'interface web dans un terminal (il en faut un : sans terminal en entrée ou en sortie le démarrage échoue avec `TtyNoTerminal`). Le serveur local tourne à côté et son adresse, avec un ticket de lancement, est dans l'écran des réglages.

## Écrans et touches {#screens}

| Écran | Touches |
|---|---|
| Sélecteur | Haut / Bas / `1`-`9`, Entrée ouvre ou déverrouille, `s` réglages, `r` rescan, `?` aide, `q` quitter |
| Déverrouillage | la phrase s'affiche en points, Retour arrière, Ctrl+U, Entrée, Échap ; faux (essais restants), détruit et occupé sont affichés |
| Pages | Entrée lire, `n` nouvelle, `/` filtrer par titre, `l` verrouiller, `b` bases, `r` recharger, `q` (deux fois sur une base sensible) |
| Lecteur | Haut / Bas / PgUp / PgDn / Espace / Début / Fin, `e` éditer, Échap retour |
| Éditeur | Ctrl+S enregistrer, Échap annuler (deux fois si modifié), flèches, Ctrl+A / Ctrl+E / Ctrl+K |
| Réglages | langue, style, thème, et la base, le mode, le niveau, l'accès, l'adresse web, les couleurs, la taille |

La souris marche aussi : la molette fait défiler, un clic sélectionne une ligne, un second l'ouvre. Le français et l'anglais suivent `LC_ALL`, `LC_MESSAGES` ou `LANG` et se changent dans les réglages.

Le terminal a aussi l'[assistant d'installation](page:install-wizard#steps) de l'application principale (dossier ou lecteur, système, mode, protection, nom, phrase de passe deux fois, résumé, exécution, lancement de la copie), la découverte d'un dossier de bases (`d`) et les réglages d'une base chiffrée déverrouillée (nom du listing, nom affiché, limite d'échecs). Le web et le terminal partagent une même base ouverte : Entrée sur une ligne déverrouillée la rejoint, et verrouiller d'un côté verrouille les deux.

## Styles et couleurs {#styles}

Cinq styles : `rounded`, `rails`, `powerline` (demande une police powerline), `plain` et `phosphor`. Les couleurs sont 16, 256 ou vraies couleurs d'après `COLORTERM` et `TERM` ; `NO_COLOR` ne garde que le gras, le souligné et l'inverse. L'écran suit un redimensionnement et les consoles Linux et Windows sont gérées (UTF-8). Style, langue et thème ne durent que la session.

## Édition et secrets {#secrets}

Une page d'une base Ouverte s'édite dans `$VISUAL` / `$EDITOR` sur un fichier temporaire privé mis à zéro puis supprimé. Une page d'une base chiffrée ne s'édite que dans l'éditeur du terminal, en mémoire : jamais un fichier. Une phrase de passe va droit dans un tampon verrouillé, un caractère à la fois, et n'est jamais affichée.

## Panique et effacement {#panic}

`Échap` trois fois en 1,2 seconde pendant qu'une base scellée ou sensible est déverrouillée l'efface, puis vide l'écran et son historique et réinitialise le terminal. Un effacement venu d'un autre déclencheur (battement, inactivité, veille, verrouillage d'écran, retrait, signal) fait de même et termine l'interface. Sans rien de sensible d'ouvert, `Échap` est un simple retour.

> [!NOTE]
> Manques : pas de recherche au-delà du filtre de titre, pas de suppression, d'historique ni de liens d'une page, pas de style ni de langue mémorisés, et l'assistant du terminal n'a pas de phrase sous contrainte, de limite d'échecs ni d'alias à la création (la limite d'échecs se change ensuite dans les réglages) ([Limites connues](page:known-limits#limits)).
