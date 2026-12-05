+++
title = "Tables"
summary = "Les tables typées : les 11 types de colonne, les vues table, cartes, kanban et calendrier, filtres, tris, groupes, sommes, changer un type de colonne sans risque et la limite de 20 000 lignes."
keywords = "tables lignes colonnes types texte nombre sélection multisélection personne date case note url relation fichier vues cartes kanban calendrier filtres tris groupe somme résumés 20000 essai à blanc"
+++

Une table est un ensemble de colonnes typées et de lignes, comme un tableur qui vérifie ce que vous tapez. Chaque ligne est son propre enregistrement : une table de 10 000 lignes garde de petites révisions et un historique par ligne. Une table contient 20 000 lignes au plus.

## Types de colonne {#types}

| Type | Contient |
|---|---|
| `text` | du texte, un par langue de contenu si vous voulez |
| `number` | un nombre fini |
| `select` | un choix |
| `multiselect` | plusieurs choix |
| `person` | un nom |
| `date` | un vrai jour |
| `checkbox` | oui ou non |
| `rating` | 0 à 5 |
| `url` | une adresse `http` ou `https` |
| `relation` | des pages, ou des lignes d'une autre table |
| `file` | des médias de la base |

Une cellule qui ne convient pas à sa colonne est refusée (`notebook.table_cell`). La première colonne est le titre : elle ne se masque, ne se supprime et ne change pas de type. Une relation ou un fichier dont la cible manque est gardé et affiché comme manquant, comme un `[[lien]]`.

## Vues {#views}

| Vue | Montre |
|---|---|
| table | lignes et colonnes, avec les résumés dessous |
| cartes | une carte par ligne, avec une couverture tirée d'une colonne fichier |
| kanban | des couloirs tirés d'une colonne select, multiselect, person, checkbox ou rating |
| calendrier | les lignes sur une colonne date |

Une vue stocke ses filtres (tous doivent correspondre), tris, regroupement, ordre des colonnes, colonnes masquées, largeurs et sommes. Le texte de recherche, les groupes repliés et le défilement ne sont pas stockés.

## Filtres, tris, groupes et sommes {#query}

Le serveur fait le travail : la page ne charge que ce qu'elle montre. Les opérateurs dépendent du type : `contains`, `eq`, `neq` et `empty` pour le texte ; `gt`, `lt` pour les nombres et notes ; `is`, `has`, `hasnot` pour les choix ; `before` et `after` pour les dates, qui acceptent aussi `today`, `today+7`, `today-3`. Le texte se compare sans casse ni accents. Un tri est stable et met les valeurs vides en dernier. Une ligne multisélection compte dans chacun de ses groupes. Sommes par colonne : `sum`, `average`, `min`, `max`, `count` pour les nombres ; `average` et `count` pour les notes ; `checked` pour les cases ; `earliest` et `latest` pour les dates ; `count`, `unique` et `empty` pour le reste. Elles couvrent toute la vue filtrée, pas seulement la page affichée.

## Changer une colonne {#columns}

Changer un type convertit chaque cellule par son texte. Avant d'écrire, un essai à blanc compte les valeurs qui seraient perdues et en montre 5 exemples, pour confirmer. Supprimer une colonne retire ses cellules et tous ses usages dans les vues. Renommer un choix le renomme dans toutes les cellules, et le fusionne avec un choix existant. Ces changements sont une seule opération tout ou rien.

## Suppression et restauration {#delete}

Supprimer une table supprime ses lignes avec elle ; la restaurer les ramène, depuis la [corbeille](page:history-and-trash#trash). Une table d'une ancienne version qui avait ses lignes dedans est découpée en enregistrements de lignes à l'ouverture.

## Limites {#limits}

- 20 000 lignes par table, 100 valeurs par cellule multiselect, relation ou fichier, 16 Kio par cellule de texte.
- La recherche dans les lignes et l'export d'une table attendent des étapes ultérieures.
