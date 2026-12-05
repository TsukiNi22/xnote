+++
title = "Installer une base"
summary = "L'assistant d'installation de l'application principale : poser xnote et une nouvelle base sur un dossier ou une clé amovible, avec mode, niveau, alias, phrase de passe, contrainte et limite d'échecs."
keywords = "installation assistant dossier clé amovible usb portable binaires linux windows mode niveau alias nom affiché phrase de passe contrainte échecs progression lancer"
+++

L'assistant est le premier écran de l'[application principale](page:roles#main). Il copie xnote et crée une base dans un dossier de votre choix : le résultat se transporte et se lance partout.

## Les étapes {#steps}

| Étape | Ce que vous choisissez |
|---|---|
| Cible | un dossier (`~/xnote`, `~/Documents/xnote`, le dossier de données ou tout chemin absolu) ou une clé amovible (listée avec son nom, son système de fichiers et son espace libre ; la base va dans `<clé>/xnote`) |
| Système | le binaire Linux `xnote`, le binaire Windows `xnote.exe` ou les deux ; un système dont le binaire manque dans le paquet est désactivé |
| Mode et niveau | le mode (Notebook, Profiler, Vault), puis Ouvert, Chiffré, Sensible ou Restreint avec les [règles de chaque mode](page:bases-and-levels#levels) |
| Nom | un alias généré (`Otter`), ou un nom affiché en clair après avoir accepté l'avertissement |
| Secrets | la phrase de passe deux fois (niveaux chiffrés), une phrase sous contrainte facultative avec son action (`decoy` ou `wipe`), et les échecs avant autodestruction (0 à 50, 5 par défaut) |
| Résumé | tout est revérifié par le serveur avant la moindre écriture |

La phrase de passe est lue dans un tampon mis à zéro une fois envoyée ; elle n'est jamais gardée dans la page.

## Ce qui est écrit {#layout}

```text
<cible>/xnote            binaire Linux
<cible>/xnote.exe        binaire Windows
<cible>/bases/<id>/      la nouvelle base
```

Les bases vivent dans `<cible>/bases/` : la copie de xnote lancée depuis `<cible>` les trouve. Chaque binaire est copié dans un fichier `.part`, vidé sur disque puis renommé ; un binaire déjà présent est gardé sauf demande d'écrasement. Une installation qui échoue supprime ce qu'elle a écrit. Une seule installation tourne à la fois.

La barre de progression suit les vraies étapes (`folder`, `linux`, `windows`, `base`, `key`, `sync`) ; `key` est la lente dérivation Argon2id d'une base chiffrée. La base est refermée dès qu'elle est écrite : **Lancer** démarre la nouvelle copie depuis la cible (sa fenêtre, son port), où vous la déverrouillez. L'application principale continue jusqu'à ce que vous la fermiez.

## Vérifications {#checks}

L'étape cible avertit déjà d'un dossier qui contient des bases (`exists`), de binaires gardés, d'un manque de place et d'un système de fichiers lent sur la clé. Une cible qui n'est pas sur un lecteur amovible listé, pas inscriptible ou pas absolue est refusée.

> [!NOTE]
> Seule la dernière installation est conservée jusqu'à la fin de l'application. Détail des routes : [API d'installation](page:install-api#routes).
