+++
title = "Historique, retour arrière, corbeille et purge"
summary = "Lire les anciennes versions d'un enregistrement, revenir en arrière comme avec git, restaurer les enregistrements supprimés et purger définitivement les vieilles révisions."
keywords = "historique révisions versions diff retour arrière restaurer corbeille supprimés purge vacuum plan tâche sauvegarde compactage"
+++

Chaque écriture garde une révision complète avec son auteur et sa date. Modifier ou supprimer un enregistrement ne perd rien.

## Historique {#history}

Sur une page, un extrait ou une entrée de journal, le tiroir d'historique liste les versions de la plus récente à la plus ancienne, montre les lignes changées et peut lire n'importe quelle version. Un enregistrement supprimé garde son historique.

## Retour arrière {#revert}

Revenir en arrière écrit une nouvelle révision avec les données d'une plus ancienne, comme `git revert` : l'historique est gardé et le retour est marqué comme tel. Les anciennes données doivent encore respecter les règles actuelles ; sinon rien n'est écrit. Les liens de l'enregistrement sont réindexés : les pages manquantes redeviennent des pages. Un retour arrière donne la révision que vous regardez ; un enregistrement modifié entre-temps donne donc un conflit au lieu d'être écrasé.

## Corbeille {#trash}

Un enregistrement supprimé va dans la corbeille, listée du plus récent au plus ancien, par genre si vous voulez. Le restaurer le ramène avec ses dernières données. Une table supprimée ramène ses lignes avec elle (une ligne supprimée dans la même milliseconde que sa table revient aussi).

## Purge {#purge}

Les vieilles révisions peuvent être retirées pour de bon, depuis les réglages de la base d'un vrai serveur. Une purge retire soit les révisions d'avant une date, soit tout sauf les N plus récentes de chaque enregistrement, pour certains genres seulement si vous voulez, et peut vider la corbeille et la copie de secours gardée depuis la dernière migration (`base.prev`). La dernière révision de chaque enregistrement est toujours gardée, ainsi que celle d'avant une suppression, sauf si la corbeille est vidée.

1. Demandez le plan : combien de révisions et d'enregistrements partiraient, la taille du fichier, et s'il existe une copie de secours. Rien n'est écrit.
2. Confirmez. La purge tourne comme une tâche avec progression, dans les étapes révisions, corbeille, fichiers, compactage et sauvegarde.
3. La base est compactée (`VACUUM`) ; sur une base Open le journal d'écriture est aussi tronqué, et sur une base scellée le fichier est de nouveau sauvegardé.

Une purge demande l'accès en écriture, et une seule tourne par base. Les fichiers qu'aucun enregistrement ni révision gardée n'utilise sont retirés (le résultat dit combien ; un fichier envoyé depuis moins de 24 heures est gardé). Un fichier scellé ne descend jamais sous 2 Mio environ. Verrouiller pendant une purge garde les lots faits et termine la tâche en échec ; un effacement panique ne sauvegarde rien. Le fichier est toujours une version ancienne entière ou une nouvelle entière.

> [!NOTE]
> Une purge est définitive. Les mémoires flash, les systèmes de fichiers à copie sur écriture et les instantanés peuvent garder d'anciens blocs, voir [Limites connues](page:known-limits#limits).
