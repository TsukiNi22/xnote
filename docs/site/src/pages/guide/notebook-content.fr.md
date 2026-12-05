+++
title = "Calendrier, tâches, journal et modèles"
summary = "Le contenu du Notebook : le calendrier, les tâches et leurs filtres, le journal d'une entrée par jour, les modèles à variables, les rétroliens et les langues du contenu."
keywords = "notebook calendrier événements tâches échéance priorité fait journal jour humeur modèles variables titre date semaine auteur rétroliens signets extraits langues du contenu auteur"
+++

Une base Notebook contient des pages, un journal, des tâches, des événements de calendrier, des signets, des extraits, des modèles et des fichiers. Chaque enregistrement est vérifié à l'écriture. Une base Notebook est toujours Open : elle n'est jamais scellée. Une ouverture en lecture seule refuse toute écriture.

## Journal {#journal}

Une entrée par jour : son id est la date (`2026-12-05`). Elle a un corps Markdown, une humeur de 0 (aucune) à 5, des étiquettes, et les tâches et événements cités ce jour-là. Une deuxième entrée pour un jour est refusée (`storage.conflict`) ; déplacer une entrée vers un autre jour est une création et une suppression. La liste se filtre par plage de dates, étiquette et humeur, la plus récente d'abord.

## Tâches {#tasks}

Une tâche a un titre, un indicateur fait, un jour d'échéance (aucun = un jour), une priorité de 1 (haute) à 3 (basse, 2 par défaut), des étiquettes, une page et une note. Cocher une tâche pose sa date de fin ; la décocher l'enlève. La liste se filtre par état, combinables :

| État | Signifie |
|---|---|
| `open` | pas faite |
| `overdue` | ouverte, échéance avant aujourd'hui |
| `today` | ouverte, échéance aujourd'hui |
| `week` | ouverte, échéance dans les 7 jours |
| `later` | ouverte, échéance au-delà |
| `someday` | ouverte, sans échéance |
| `done` | faite |

Elle se filtre aussi par étiquette, par page et par plage d'échéance, et se trie par échéance, priorité, titre ou création. Il n'y a pas encore de récurrence.

## Calendrier {#calendar}

Un événement a un titre, un jour de début, un dernier jour facultatif (plusieurs jours), une heure de début et de fin facultatives (sans heure : toute la journée), un genre (`meeting`, `deadline`, `personal`, `travel`, `focus`), une note et des étiquettes. La vue calendrier lit une plage de 366 jours au plus en un appel : les événements qui la recoupent, les tâches dues dans la plage et les jours de journal. Au-delà de 5 000 événements ou 5 000 tâches, les plus récents sont coupés et la réponse le dit.

## Modèles {#templates}

Un modèle fabrique une page ou une entrée de journal à partir d'un texte à variables. Une variable inconnue reste telle quelle.

| Variable | Valeur |
|---|---|
| `{{title}}` | le titre donné (la date pour une entrée de journal sans titre) |
| `{{date}}` | le jour choisi, sinon aujourd'hui |
| `{{time}}` | l'heure choisie, sinon l'heure locale |
| `{{week}}` | la semaine ISO de la date, par exemple `2026-W49` |
| `{{author}}` | l'auteur de l'écriture |

Un modèle peut avoir un texte par langue de contenu. Le modèle `blank` existe toujours ; une nouvelle base Notebook reçoit aussi les modèles de départ. Une page issue d'un modèle prend un id libre tiré de son titre (`-2`, `-3`... s'il est pris) et va dans le dossier `Inbox` sauf indication contraire. Une entrée de journal issue d'un modèle pour un jour qui en a déjà une est refusée, sauf si vous choisissez d'ajouter : le texte est ajouté après une ligne vide. Un essai à blanc montre ce qui serait écrit sans rien écrire.

## Rétroliens {#backlinks}

Tout enregistrement du Notebook montre ce qui pointe vers lui : les `[[liens]]` des pages, tâches, événements, signets et extraits, les mentions du journal et les pages issues d'un modèle. Un lien vers une page qui n'existe pas encore a quand même des rétroliens, donc la page manquante se voit dans le [graphe](page:link-graph#categories).

## Langues du contenu et auteur {#languages}

Une base garde ses langues de contenu (1 à 16, une par défaut), ce qu'il faut montrer quand un enregistrement n'a pas de texte dans la langue affichée (le texte par défaut, un texte quelconque, ou le masquer) et l'auteur par défaut. Tout est stocké dans la base, partagé par tous ses utilisateurs, et survit à une fenêtre au profil effacé. Retirer une langue ne supprime aucune traduction.

## Signets et extraits {#others}

Un signet n'accepte que les adresses `http` et `https` (`javascript:`, `data:` et `file:` sont refusés) ; son site est lu dans l'adresse. L'aperçu du lien reste vide jusqu'à une prochaine étape. Un extrait a un titre, un nom de syntaxe et son code.
