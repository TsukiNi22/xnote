+++
title = "Recherche"
summary = "Recherche plein texte d'une base : la palette, les fautes de frappe, les niveaux, la complétion, les éléments liés, la recherche entre bases et l'index construit en arrière-plan."
section = "guide"
order = 16
keywords = "recherche palette ctrl+k fts5 index faute floue c2dmp phonétique préfixe sous-chaîne niveaux bm25 complétion liés classement récents entre bases construction progression reconstruction"
+++

Chaque base a son propre index de recherche, dans son propre fichier SQLite (FTS5). La base de données le tient à jour à chaque écriture (création, modification, suppression, retour à une version, restauration, purge) : une recherche voit toujours les enregistrements actuels, jamais un enregistrement supprimé.

## La palette {#palette}

`Ctrl+K` ou `/` ouvre la palette. Pendant la frappe, le serveur répond avec un groupe par type (pages, tâches, journal, favoris, extraits, tables et lignes, médias...), chacun avec son nombre ; `Tab` passe d'un groupe à l'autre. Les mots trouvés sont surlignés, `Droite` prend la complétion fantôme du dernier mot, et une faute de frappe propose « Vouliez-vous dire ». L'aperçu d'un enregistrement montre ses enregistrements liés.

| Vous tapez | Trouve |
|---|---|
| `capteur` | le mot, son préfixe, l'intérieur d'un mot plus long et les graphies proches (`capter`) |
| `#hardware` | les enregistrements qui ont ce tag |
| `in:pages capteur` | seulement ce type |
| `pain levain` | d'abord ceux qui ont les deux mots ; si aucun ne les a tous, ceux qui en ont une partie (la palette le dit) |

## Ordre des résultats {#tiers}

Les résultats viennent en cinq niveaux, le meilleur d'abord : exact, préfixe, mot, sous-chaîne, flou (fautes par c2dmp et clé phonétique française). Dans un niveau, BM25 les classe, avec un bonus pour la langue de la base.

## Complétion et propositions {#completion}

Les champs de recherche du wiki, du journal, des favoris, des extraits et des tables proposent les mots de la base (`Haut` / `Bas`, `Tab` / `Entrée`, `Échap`). Le serveur complète aussi les titres, tags, personnes, sections et valeurs de propriétés, trouve les enregistrements liés à un autre, et propose une section et des tags pour un texte en cours d'écriture.

## Entre bases {#cross-base}

La palette cherche aussi dans les autres bases déverrouillées que la fenêtre peut voir, un groupe par base. Une base Open ne voit que les autres bases Open ; une base sensible voit toutes les bases déverrouillées. Une base verrouillée n'est jamais fouillée. Une ligne d'une autre base demande d'ouvrir cette base d'abord.

## Index en construction {#building}

Une base créée par un xnote plus ancien reçoit son index à sa première ouverture en écriture : la mise à niveau elle-même prend quelques secondes quelle que soit la taille, puis l'index se remplit en arrière-plan entre vos requêtes (environ 1 ms par enregistrement). Jusqu'à la fin, la recherche marche sur ce qui est déjà indexé et la palette indique « l'index de recherche est en cours de construction » avec la progression. Si xnote s'arrête au milieu, l'ouverture suivante reprend là où il s'était arrêté. Une ouverture en lecture seule ne le construit pas.
