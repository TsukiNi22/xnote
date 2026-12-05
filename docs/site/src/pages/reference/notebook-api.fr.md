+++
title = "API Notebook (M4)"
summary = "Les routes, événements et codes d'erreur ajoutés en v1.4.0 : calendrier, tâches, modèles, rétroliens, réglages du contenu, fichiers, tables, graphe, historique, retour arrière, corbeille et purge."
keywords = "api routes calendrier tâches journal modèles use rétroliens réglages contenu blobs envoi range tables lignes requête colonnes type options graphe historique retour arrière corbeille purge plan tâche événements change table job erreurs codes"
+++

Toutes les routes sont sous `/api/v1/b/{b}` et suivent les [conventions](page:api#conventions). Elles marchent pareil sur une base Open et sur une base scellée ; une ouverture en lecture seule répond 403 `storage.read_only` à toute écriture ; une base scellée verrouillée répond 423 `api.base_locked`. Les contrats sont `docs/dev/api/M4-4A.md` à `M4-4D.md`.

## Routes {#routes}

| Route | Fait |
|---|---|
| `GET /calendar?from=&to=&show=` | événements qui recoupent la plage, tâches dues et jours de journal ; 366 jours au plus ; `from` et `to` ensemble |
| `GET /tasks?state=&tag=&page=&from=&to=&today=&sort=` | liste de tâches filtrée (états `open`, `overdue`, `today`, `week`, `later`, `someday`, `done`) |
| `GET /journal?from=&to=&tag=&mood=&order=` | liste du journal filtrée |
| `POST /templates/{id}/use` | fabrique une page ou une entrée de journal ; corps `{author, into?, title?, date?, time?, lang?, id?, data?, dryRun?}` |
| `GET /{kind}/{id}/backlinks` | `[{kind, id, edge, title, date}]`, 2000 au plus |
| `GET`, `PUT /settings/content` | langues du contenu et auteur par défaut ; `PUT` demande `If-Match` (0 avant la première écriture) |
| `POST /blobs` | envoie un fichier : corps brut, `Content-Length` obligatoire, 4 Gio au plus ; 201, ou 200 avec `reused: true` |
| `GET /blobs/{id}` | les octets, avec `Range`, `If-Range`, 206, 416 ; `?download=1` pour une pièce jointe |
| `GET /blobs/{id}/info`, `GET /blobs/usage`, `DELETE /blobs/{id}` | `{id, size, mime, type, created}`, `{count, bytes, duress}`, suppression (refusée tant qu'un enregistrement l'utilise) |
| `GET /tables/{t}/rows?view=&filter=&sort=&q=&group=&key=&sum=&cols=&lang=&today=&limit=&cursor=` | les lignes d'une table, filtrées, triées, groupées, sommées |
| `POST /tables/{t}/columns/{c}/type` | convertit une colonne ; `dryRun` compte les valeurs perdues |
| `DELETE /tables/{t}/columns/{c}`, `POST /tables/{t}/columns/{c}/options` | supprime une colonne, renomme un choix ; chacune demande le `If-Match` de la table |
| `GET /graph?view=&categories=&open=&around=&depth=&limit=` | nœuds, arêtes et catégories de la base |
| `GET /{kind}/{id}/history`, `GET /{kind}/{id}/history/{rev}` | révisions de la plus récente à la plus ancienne, une révision avec son instantané |
| `POST /{kind}/{id}/revert` | `{author, rev?}` avec `If-Match` : une nouvelle révision d'une ancienne, ou la restauration d'un enregistrement supprimé |
| `GET /trash?kind=` | enregistrements supprimés, du dernier supprimé au premier |
| `POST /purge/plan`, `POST /purge`, `GET /purge` | ce qu'une purge retirerait, la lance (202, une tâche), la dernière tâche de purge |

`graph`, `trash`, `purge` et `settings` sont des routes d'une base, plus des genres d'enregistrement (400 `storage.invalid_kind`). Les listes d'un genre gardent la forme à curseur ; une liste filtrée ajoute `total`.

## Événements {#events}

| Événement | Quand |
|---|---|
| `change {base, kind, id, op, rev, author}` | tout enregistrement écrit ; `op` vaut `create`, `update`, `delete` ou `revert` (une restauration est un retour arrière) ; l'usage d'un modèle envoie celui de l'enregistrement créé |
| `table {base, table, op, rows, rev, author}` | une route de colonne (`type`, `delete_column`, `options`) a tourné ; aucun `change` par ligne n'est envoyé pour elle |
| `job {id, kind: "purge", base, state, progress, stage}` | chaque étape d'une purge ; la dernière est `done` ou `failed` |

Le graphe n'a pas d'événement : la page le relit après un `change`.

## Nouveaux codes d'erreur {#errors}

| Statut | Code | Quand |
|---|---|---|
| 400 | `notebook.table_cell` | une cellule refusée par le type de sa colonne |
| 400 | `notebook.table_column` | colonne inconnue, colonne titre modifiée, écriture de table qui retire ou retype une colonne, vue qui nomme une colonne inutilisable |
| 400 | `notebook.table_query` | un filtre, tri, groupe, key, sum, cols, lang, today ou curseur d'une requête de lignes refusé |
| 404 | `notebook.table_missing` | une ligne écrite pour une table qui n'existe pas ou est supprimée |
| 400 | `graph.invalid_query` | un paramètre de graphe refusé (view, catégorie, depth, limit, open) |
| 404 | `graph.node_not_found`, `graph.unsupported` | `around` ne nomme aucun nœud ; le mode de la base (Vault) n'a pas de graphe |
| 404 | `storage.revision_not_found` | la révision a été purgée ou jamais écrite |
| 409 | `storage.purge_busy` | une purge de cette base tourne |
| 404 | `storage.blob_not_found` | id de fichier inconnu ou invalide |
| 409 | `storage.blob_in_use` | suppression d'un fichier qu'un enregistrement vivant utilise |
| 413 | `storage.blob_too_large` | plus de 4 Gio, ou plus d'octets qu'annoncé |
| 415 | `storage.blob_mime` | type refusé, ou contenu qui ne correspond pas au type déclaré |
| 416 | `storage.blob_range` | `Range` hors de la taille |
| 429 | `storage.blob_busy` | deux envois tournent déjà sur cette base |
| 507 | `storage.no_space` | la place libre du dossier de la base est sous `Content-Length` |
| 500 | `storage.blob_damaged` | une taille ou une étiquette ne correspond pas (sans détail) |
| 503 | `storage.base_closed` | la base a été verrouillée ou effacée pendant la requête |

Aussi utilisés : `notebook.invalid` et `notebook.limit` (un enregistrement refusé), `notebook.unknown_kind`, `api.precondition_required` (428, une écriture sans `If-Match`), `storage.conflict` (409, `info.rev` est la révision courante) et `api.timeout` (504, le worker de la base a mis plus de 15 s). Un 5xx ne donne jamais de détail.

## Fichiers par l'API {#blobs}

Un envoi est le fichier brut comme corps avec son `Content-Type` ; ni formulaire ni JSON. Un fichier ouvert directement reçoit `Content-Security-Policy: default-src 'none'; sandbox`. Au-dessus du niveau 0 la réponse est `Cache-Control: no-store` sans validateur ; sur une base Open de niveau 0 elle a un `ETag` fort et répond 304. Le format du fichier est dans [Format des fichiers](page:blob-format#layout).
