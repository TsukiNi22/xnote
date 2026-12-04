+++
title = "API JSON"
summary = "Résumé des conventions de /api/v1, des routes d'enregistrements, des erreurs et des événements ; le contrat complet est ARCHITECTURE section 6."
keywords = "api json rest enregistrements routes if-match révision patch curseur limit fields erreurs statuts codes événements sse conflit 409"
+++

Contrat complet : [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 6. Cette version sert les routes ci-dessous.

## Conventions {#conventions}

- Succès : `{"data": ..., "rev": <n>}`. Erreur : le statut HTTP et `{"error": {"code": "storage.conflict", "message": "...", "info": null}}`.
- Un enregistrement est `{id, rev, created, updated, data}` ; `created` et `updated` sont du texte ISO 8601 UTC.
- Les écritures portent `author` (nom affiché, 128 octets au plus) : `{author, id?, data}` sur `POST`, `{author, data}` sur `PUT` et `PATCH`, `?author=` sur `DELETE`.
- `PUT`, `PATCH` et `DELETE` demandent `If-Match: <rev>` (la révision lue, nue ou entre guillemets).
- `PATCH` est un JSON merge patch (RFC 7386) de `data` ; `PUT` le remplace.
- Listes : `?limit=` (1 à 1000, 100 par défaut), `?cursor=` (le `next` de la page précédente), `?fields=` (seulement ces membres de `data`).

## Routes {#routes}

| Route | Rôle |
|---|---|
| `GET /api/v1/session` | rôle, version, langue, drapeaux de la base ouverte |
| `GET /api/v1/bases` | les bases de l'installation |
| `GET`, `POST /api/v1/b/{b}/{kind}` | liste avec curseur, création avec un id client optionnel |
| `GET`, `PUT`, `PATCH`, `DELETE /api/v1/b/{b}/{kind}/{id}` | lire, remplacer, merge patch, supprimer |
| `GET /api/v1/events` | événements serveur : `change`, `heartbeat` |

Les kinds du Notebook sont `pages`, `journal`, `tasks`, `media`, `bookmarks`, `snippets`, `tables`, `templates` et `calendar`. Un `kind` est `[a-z0-9_]{1,32}` ; un `id` est `[A-Za-z0-9._-]{1,128}` et ne commence pas par `.`.

## Erreurs {#errors}

| Statut | Code | Quand |
|---|---|---|
| 400 | `api.bad_request`, `storage.invalid_kind`, `storage.invalid_id` | corps, id, kind, `If-Match`, `limit` ou curseur invalide |
| 400 | `notebook.invalid`, `notebook.limit`, `notebook.unknown_kind` | enregistrement Notebook refusé (champs, limites, kind) |
| 400 | `storage.invalid_cursor` | curseur non émis par le serveur |
| 401 | `server.unauthorized` | pas de cookie de session valide |
| 403 | `server.bad_host`, `server.bad_origin`, `server.bad_ticket`, `storage.read_only` | requête refusée |
| 404 | `server.not_found`, `api.base_not_found`, `storage.not_found` | route, base ou enregistrement inconnu |
| 409 | `storage.conflict` | `If-Match` plus ancien que l'enregistrement (`info.rev` est l'actuel), ou l'id proposé est pris |
| 428 | `api.precondition_required` | écriture sans `If-Match` |
| 500 | `storage.io`, `server.internal` | échec interne, aucun détail envoyé |
| 503 | `server.too_many_streams` | un quatrième flux d'événements |

Le client web ne s'appuie que sur le statut HTTP et sur `storage.conflict` (409). Rien d'interne ne sort du processus dans une 500.

## Événements {#events}

`GET /api/v1/events` diffuse `change` (`{base, kind, id, op, rev, author}` après chaque écriture validée, `op` vaut `create`, `update`, `delete` ou `revert`) et `heartbeat` toutes les 15 secondes.
