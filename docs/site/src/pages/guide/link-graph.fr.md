+++
title = "Le graphe des liens"
summary = "Le graphe d'une base : ce que montre chaque catégorie, les filtres, le focus sur un nœud, les catégories seules et la limite des grosses bases."
keywords = "graphe liens nœuds arêtes catégories orphelines manquantes journal section étiquette média filtre autour profondeur catégories seules limite"
+++

Le graphe dessine les enregistrements d'une base et ce qui les relie. Il est lu depuis les enregistrements vivants et l'index des liens : c'est toujours l'état actuel, et un enregistrement supprimé n'y figure jamais. Ne le confondez pas avec le [graphe du projet](page:graph) de cette documentation.

## Catégories {#categories}

| Catégorie | Montre |
|---|---|
| `page` | les pages avec au moins un lien entrant ou sortant |
| `orphan` | les pages sans aucun lien |
| `missing` | les pages visées par un lien et qui n'existent pas encore |
| `journal` | les entrées de journal d'où part un lien |
| `section` | un nœud par dossier, relié à ses pages |
| `tag` | un nœud par étiquette |
| `media` | les fichiers qu'une page intègre |
| autres genres | tâches, événements, modèles, signets, extraits et lignes de table, seulement quand un lien les touche |

Les arêtes de section, d'étiquette et de média sont dessinées en clair. Une base Vault n'a pas de graphe.

## Utilisation {#use}

- Activez ou masquez les catégories dans la légende.
- Faites le focus sur un nœud et ses voisins jusqu'à 3 liens de distance.
- Catégories seules : un nœud par catégorie avec son compte, et une catégorie peut être rouverte pour montrer ses nœuds.
- Une grosse base est coupée à 2 000 nœuds par défaut (5 000 au plus) : les plus proches du focus d'abord, puis les plus reliés. La réponse dit quand elle coupe, et compte quand même tout le graphe.
- Le graphe est reconstruit après les changements de la base.
