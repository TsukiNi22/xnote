+++
title = "API JSON"
summary = "Résumé des conventions de /api/v1, des routes d'enregistrements, des erreurs et des événements ; le contrat complet est ARCHITECTURE section 6."
keywords = "api json rest enregistrements routes if-match révision patch curseur limit fields erreurs statuts codes événements sse conflit 409"
+++

Contrat complet : [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 6. Cette version sert les routes ci-dessous ; les routes d'installation, de tâches, de recherche et de réglages sont dans l'[API d'installation](page:install-api#routes) ; les routes du calendrier, des tâches, des modèles, des fichiers, des tables, du graphe, de l'historique et de la purge sont dans l'[API Notebook](page:notebook-api#routes).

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
| `GET /api/v1/session` | rôle, `appRole` (`main`, `launcher`, `serve`), version, langue, drapeaux de la base ouverte, `launchBase` (id de la base verrouillée donnée en ligne de commande) |
| `GET /api/v1/bases` | les bases de l'installation |
| `GET`, `POST /api/v1/b/{b}/{kind}` | liste avec curseur, création avec un id client optionnel |
| `GET`, `PUT`, `PATCH`, `DELETE /api/v1/b/{b}/{kind}/{id}` | lire, remplacer, merge patch, supprimer |
| `GET /api/v1/bases` | toutes les bases trouvées, avec niveau et état (n'en ouvre aucune) |
| `POST /api/v1/bases` | crée une base, déjà déverrouillée (201) |
| `POST /api/v1/bases/{b}/unlock` | déverrouille une base scellée (`passphrase` en base64, `readOnly` facultatif) |
| `POST /api/v1/bases/{b}/open` | ouvre une base Ouverte (sans phrase de passe), `readOnly` facultatif |
| `POST /api/v1/bases/{b}/lock` | l'enregistre, met à zéro et la verrouille |
| `POST /api/v1/panic` | efface tout le sensible, puis 401 jusqu'au prochain lancement |
| `POST /api/v1/heartbeat` | battement de la page d'une base sensible (`{ttl: 20}`) |
| `GET /neutral` | page blanche sans cookie, `Clear-Site-Data` |
| `GET /api/v1/b/{b}/search` | recherche plein texte : `q`, `kinds`, `lang`, `limit`, `group=kind`, pages à curseur ; `index: {state, pending, progress}` ([Recherche](page:search)) |
| `GET /api/v1/b/{b}/search/status`, `POST .../search/rebuild` | état de l'index (`building` pendant le remplissage), reconstruction en tâche |
| `GET /api/v1/b/{b}/complete`, `GET .../search/related`, `POST .../search/classify` | complétion des mots, titres, tags, personnes, sections, valeurs ; enregistrements liés ; propositions de section et de tags |
| `GET`, `PUT /api/v1/b/{b}/palette/recents` | les récents de la palette, en mémoire seulement |
| `GET /api/v1/search?from=` | recherche dans les bases déverrouillées que la fenêtre peut voir |
| `GET /api/v1/events` | événements serveur : `change`, `heartbeat`, `lock`, `wipe`, `job` |

Les kinds du Notebook sont `pages`, `journal`, `tasks`, `media`, `bookmarks`, `snippets`, `tables`, `templates` et `calendar`. Un `kind` est `[a-z0-9_]{1,32}` ; un `id` est `[A-Za-z0-9._-]{1,128}` et ne commence pas par `.`.

## Erreurs {#errors}

| Statut | Code | Quand |
|---|---|---|
| 400 | `api.bad_request`, `storage.invalid_kind`, `storage.invalid_id` | corps, id, kind, `If-Match`, `limit` ou curseur invalide |
| 400 | `notebook.invalid`, `notebook.limit`, `notebook.unknown_kind` | enregistrement Notebook refusé (champs, limites, kind) |
| 400 | `storage.invalid_cursor` | curseur non émis par le serveur |
| 400 | `search.invalid_query`, `search.invalid_cursor` | une requête hors des règles (longueur, mots, tags, caractère de contrôle) ; un curseur d'une autre requête |
| 409 | `search.rebuild_busy` | une reconstruction de l'index tourne déjà |
| 503 | `search.index_damaged` | l'index est abîmé ; une base en écriture lance une reconstruction |
| 401 | `server.unauthorized` | pas de cookie de session valide |
| 403 | `server.bad_host`, `server.bad_origin`, `server.bad_ticket`, `storage.read_only` | requête refusée |
| 404 | `server.not_found`, `api.base_not_found`, `storage.not_found` | route, base ou enregistrement inconnu |
| 409 | `storage.conflict` | `If-Match` plus ancien que l'enregistrement (`info.rev` est l'actuel), ou l'id proposé est pris |
| 400 | `install.invalid_level`, `install.invalid_alias`, `install.invalid_passphrase` | création refusée : règle de niveau du mode, alias, phrase de passe (base64, 1 à 1024 octets, différente de celle de contrainte) |
| 403 | `install.wrong_passphrase`, `install.level_refused` | mauvaise phrase (`info.remaining` essais restants, `null` sans limite) ; base non Ouverte dans l'application principale |
| 409 | `install.not_sealed`, `install.already_unlocked`, `install.unlock_busy`, `install.base_exists`, `install.sealed` | verrou ou déverrouillage d'une base Ouverte, ouverture d'une base chiffrée (utiliser le déverrouillage), base déjà déverrouillée, déverrouillage en cours, dossier pris |
| 410 | `install.base_destroyed` | l'autodestruction a eu lieu : cette réponse et toutes les suivantes |
| 413 | `server.payload_too_large` | corps de phrase de passe de plus de 16 Kio |
| 428 | `api.precondition_required` | écriture sans `If-Match` |
| 500 | `storage.io`, `server.internal` | échec interne, aucun détail envoyé |
| 503 | `server.too_many_streams` | un quatrième flux d'événements |

Le client web ne s'appuie que sur le statut HTTP et sur `storage.conflict` (409). Rien d'interne ne sort du processus dans une 500.

## Événements {#events}

`GET /api/v1/events` diffuse `change` (`{base, kind, id, op, rev, author}` après chaque écriture validée, `op` vaut `create`, `update`, `delete` ou `revert`) et `heartbeat` toutes les 15 secondes.

`lock {base}` : une base a été verrouillée (par la route, l'inactivité ou la garde) ; la page qui l'affiche revient au sélecteur. `wipe {}` : tout le sensible a disparu (aucune raison n'est envoyée) ; la page devient blanche et va sur `/neutral`. Les routes scellées répondent `Cache-Control: no-store` ; un verrou envoie aussi `Clear-Site-Data: "cache", "storage"`. La phrase de passe d'une base sensible n'est jamais dans une chaîne : le serveur lit le corps du déverrouillage et de la création dans un tampon verrouillé (`req.body` reste vide).
