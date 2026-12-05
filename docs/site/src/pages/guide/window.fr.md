+++
title = "La fenêtre de l'application"
summary = "Les moteurs de fenêtre (WebKitGTK, WebView2, Chromium ou Edge --app, navigateur par défaut), ce que chacun laisse sur le disque et ce qui se passe quand aucun n'est utilisable."
keywords = "fenêtre webview webkitgtk webview2 chromium edge app navigateur moteur profil ram sensible --window none adresse repli"
+++

xnote affiche son interface dans la fenêtre du premier moteur utilisable. `--window auto` (défaut) parcourt cette liste ; `--window webview|app|browser|none` en force un, et `--no-window` vaut `--window none`.

## Moteurs {#backends}

| Moteur | Linux | Windows | Traces sur le disque |
|---|---|---|---|
| `webview` | WebKitGTK 6.0, sinon 4.1, chargé à l'exécution (rien n'est lié) | WebView2 (InPrivate) | aucune |
| `app` | fenêtre `--app` de type Chromium : `chromium`, `chromium-browser`, `google-chrome`, `brave` | Edge `--app` | un profil en RAM, effacé à la fermeture |
| `browser` | `xdg-open` (navigateur par défaut) | le navigateur par défaut | oui |
| `none` | affiche l'adresse | affiche l'adresse | aucune |

La fenêtre webview n'a ni cache, ni cookie, ni stockage sur le disque, pas de menu contextuel, et n'affiche que l'origine du serveur local ; les autres liens et nouvelles fenêtres sont ignorés. L'inspecteur n'existe que dans les builds Debug. Une fenêtre Chromium utilise un profil privé dans `$XDG_RUNTIME_DIR` ou `/dev/shm`, mis à zéro et supprimé à la fin ; le navigateur meurt avec xnote.

## Bases sensibles {#sensitive}

Le navigateur par défaut garde historique et cache : il n'est utilisé que pour une base simple (une base Ouverte donnée en ligne de commande, ou `--demo`). Pour une base scellée ou sensible, et pour le sélecteur (qui peut en ouvrir une), la chaîne l'ignore. Edge `--app` est refusé sous Windows pour la même raison : son profil est dans le dossier temporaire. Quand plus rien n'est utilisable, xnote affiche l'adresse de lancement et attend ; un moteur forcé qui manque est une erreur.

## Fermeture {#closing}

Fermer la fenêtre, `Esc` trois fois ou un effacement termine l'exécution. Sous Windows le processus de la fenêtre tourne dans un objet Job qui le tue si xnote s'arrête, quelle qu'en soit la façon. Le titre de la fenêtre est le nom listé de la base.

> [!NOTE]
> La fenêtre Windows, Edge `--app` et la mort par objet Job ne sont vérifiés que sous wine jusqu'à un vrai essai sous Windows : voir [Limites connues](page:known-limits#limits).
