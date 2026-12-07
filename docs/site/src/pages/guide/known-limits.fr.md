+++
title = "Limites connues"
summary = "Ce qu'une base scellée ou sensible ne protège pas : mémoire verrouillée, swap, flash et instantanés, copies hors ligne, leurres."
keywords = "limites connues swap mlock memlock rlimit ssd flash usure btrfs instantané copy-on-write hors ligne compteur leurre tampon socket modèle de menace"
+++

Une base scellée protège le contenu contre qui détient le fichier sans la phrase de passe, et contre les essais via xnote. Elle ne protège pas une machine déjà compromise (enregistreur de frappe, root). Les limites ci-dessous sont honnêtes ; les trois premières peuvent être réduites par votre configuration.

## Limites {#limits}

| Limite | Ce qui se passe | Que faire |
|---|---|---|
| Mémoire verrouillée | les secrets restent hors du swap seulement dans la limite de `RLIMIT_MEMLOCK` (souvent 8 Mio sur un poste, 64 Kio en conteneur ; l'ensemble de travail minimum sous Windows). Au-delà ils sont quand même mis à zéro et gardés hors des core dumps mais peuvent être swappés | relever la limite (`ulimit -l`, `LimitMEMLOCK=`, `/etc/security/limits.conf`) pour une grande base |
| Swap | la mémoire SQLite d'une base scellée est effacée à la libération mais pas verrouillée ; le zram de Fedora est en RAM seulement, un swap disque garde d'anciennes pages | utiliser zram ou un swap chiffré |
| Tampon de socket | la bibliothèque HTTP lit les premiers octets d'une requête, phrase de passe comprise, dans un tampon de 4 Kio (tas) libéré avec la connexion sans mise à zéro ; son tampon de pile de 16 Kio est écrasé juste après la lecture | rien ; il vit le temps d'une requête |
| Flash, SSD | le nivellement d'usure garde d'anciens blocs : les octets d'emplacement écrasés peuvent survivre à une autodestruction ou un effacement sous contrainte | il faut encore la phrase et le coût d'Argon2id ; chiffrer le disque entier |
| Systèmes de fichiers à copie sur écriture, instantanés | btrfs, ZFS, APFS, instantanés et sauvegardes gardent le fichier précédent après une destruction ou un effacement sous contrainte | idem, et garder les bases hors des volumes à instantanés |
| Copie hors ligne | le compteur d'échecs n'est pas authentifié et une copie n'en a pas : il n'arrête que les essais via xnote | une longue phrase ; le coût d'Argon2id fait le reste |
| Deux copies | deux copies du fichier prises à des moments différents montrent quelle région a changé | garder les copies hors de portée |
| Base Ouverte sensible | une base Ouverte de niveau 2 est sensible (mémoire durcie, effacements) mais **pas chiffrée** : son dossier est lisible par tous | utiliser le niveau 3 (Restreint) quand le fichier lui-même doit être protégé |
| Verrou d'une base Ouverte | une base Ouverte reste ouverte jusqu'à la fin de l'application et son Verrouiller répond 409 ; seule la panique ou la sortie la ferme | quitter l'application |
| Leurre | crédible seulement rempli et utilisé comme une vraie base | le remplir et l'ouvrir de temps en temps |
| Windows | seul un vrai Windows peut confirmer la fenêtre WebView2, Edge `--app`, la mort par objet Job à la sortie, les événements de fermeture de console, déconnexion et arrêt, et la sortie de job du lancement de l'assistant ; ils ne sont vérifiés que sous wine | signaler ce que vous voyez sous Windows |
| Chargeur WebView2 | `WebView2Loader.dll` est un fichier à côté de `xnote.exe` (pas de chargeur intégré) ; sans lui ou sans le runtime Evergreen l'application Windows utilise Edge `--app`, puis le navigateur | garder la DLL avec `xnote.exe` (les paquets et l'assistant le font) |
| Aucun moteur de fenêtre | sans webview ni Chromium / Edge, une base sensible n'a pas de fenêtre : xnote ouvre l'interface terminal si on est dans un terminal, sinon affiche l'adresse, et n'utilise jamais le navigateur par défaut (il garde des traces) | installer WebKitGTK ou un Chromium |
| Fenêtre de navigateur | un navigateur ouvert sur une installation de bases Ouvertes seulement reste ouvert si une base scellée est ensuite créée depuis le sélecteur | le fermer, et ouvrir la base scellée dans une fenêtre ou le terminal |
| Second lancement | seule une fenêtre webview ou `--app` peut être remontée ; avec le navigateur ou le terminal le second lancement dit de passer à la copie qui tourne ; un fichier `.lock` vide reste après la sortie | passer à la copie qui tourne |
| Index de recherche en construction | après la mise à niveau d'une grosse base, l'index se remplit en arrière-plan : d'ici là une recherche peut manquer des enregistrements (la réponse le dit, avec la progression) | attendre la fin ; il reprend après un redémarrage |
| Manques du terminal | pas de recherche plein texte (seulement le filtre de titre), pas de suppression, d'historique ni de liens d'une page, pas de style ni de langue mémorisés, et l'assistant du terminal n'a pas de phrase sous contrainte, de limite d'échecs ni d'alias à la création | utiliser l'interface web pour cela ; la limite d'échecs se change ensuite dans les réglages |
| Tâche d'installation | seule la dernière est conservée jusqu'à la fin de l'application | lire son résultat avant d'en lancer une autre |
| Fichiers en mémoire | les morceaux en clair d'un fichier passent par les tampons de chaînes de la bibliothèque HTTP (libérés sans effacement), et le pipeline média de la vue web et PDF.js gardent du contenu décodé hors de portée de l'effacement de xnote | le verrouillage recharge la page ; verrouiller la base à la fin |
| Traces des fichiers | les dates des fichiers sont visibles ; sur une base chiffrée (pas restreinte) la taille exacte se voit (taille en clair plus 28 octets par Mio) ; flash, systèmes à copie sur écriture et instantanés gardent d'anciens blocs après un écrasement ou une purge | utiliser une base restreinte (remplissage) et un chiffrement de disque complet |
| Contrainte et fichiers | les fichiers des régions réelle et leurre sont dans un même dossier : tailles et dates visibles pour qui connaît les deux phrases | lire l'avis unique avant le premier envoi |

> [!NOTE]
> La page, le navigateur et la fenêtre sont hors de portée de xnote : une base sensible n'écrit rien dans le stockage du navigateur, mais une capture d'écran, un gestionnaire de presse-papiers ou le navigateur lui-même peuvent garder ce que vous voyez.
