+++
title = "Stockage"
summary = "Le dossier de base, son fichier SQLite, les révisions, les arêtes et le thread d'écriture unique."
keywords = "stockage base dossier sqlite wal verrou migration schéma enregistrements révisions revert historique arêtes rétroliens worker"
+++

## Dossier de base {#folder}

| Chemin | Contient |
|---|---|
| `<base>/base.xnote` | le fichier SQLite (base ouverte, mode WAL) |
| `<base>/blobs/` | médias et documents |
| `<base>/base.prev` | sauvegarde faite avant de migrer une base plus ancienne |
| `<base>/.lock` | le cœur en cours : PID et jeton aléatoire |

Un seul cœur par dossier de base : une seconde ouverture échoue avec `storage.base_locked`. Une base peut s'ouvrir en lecture seule (toute écriture répond 403 `storage.read_only`).

## Schéma et migrations {#schema}

Le schéma est une liste de migrations numérotées (`PRAGMA user_version`, une transaction chacune). La migration 1 crée `meta`, `records`, `revisions` et `edges` ; la migration 2 la table `blobs` ; la migration 3 l'index de recherche (tables FTS5 et leurs déclencheurs), laissé vide puis rempli en arrière-plan par le worker d'une base en écriture, et repris après un arrêt ([Recherche](page:search#building)). Une base écrite par un xnote plus récent est refusée avec `storage.schema_too_new`.

## Enregistrements et historique {#records}

- Un enregistrement est un document JSON identifié par kind et id (un id client est gardé, sinon un ULID), listé par ordre de création avec des pages à curseur.
- Une écriture nomme la révision lue : une révision périmée échoue avec `storage.conflict`. Une suppression est logique ; le même id peut être recréé avec son historique.
- Chaque écriture garde une révision complète avec son auteur et le tag IA. Un revert écrit une nouvelle révision (un enregistrement supprimé peut aussi être restauré) ; les anciennes révisions peuvent être purgées (voir [Historique](page:history-and-trash#purge)). Les fichiers sont rangés à part des enregistrements, voir [Format des fichiers](page:blob-format#layout).

## Arêtes et écrivain {#edges}

Les arêtes relient des paires kind + id, et la cible peut ne pas exister encore : les `[[liens]]` d'une page du Notebook deviennent des arêtes, et les rétroliens les relisent. Chaque base a un seul thread d'écriture (`BaseWorker`) : les tâches s'exécutent dans l'ordre, résultats et erreurs reviennent par des futures, et chaque écriture validée est envoyée aux écouteurs (les événements `change`).
