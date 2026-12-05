+++
title = "API d'installation"
summary = "Les routes de M3 : assistant d'installation, cibles, tâches et événement job, lancement, recherche de bases et réglages de base, avec leurs rôles et erreurs."
keywords = "api installation cibles vérification tâches job sse événement lancer recherche réglages rôles principale lanceur erreurs install.busy appRole charge"
+++

Contrat complet : [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 6, « Install, roles and settings ». Toutes les routes sont sous `/api/v1`, suivent les [conventions](page:api#conventions) et répondent `no-store`.

## Routes {#routes}

| Route | Rôle | Fait |
|---|---|---|
| `GET /session` | tous | gagne `appRole` : `main`, `launcher` ou `serve` |
| `GET /install` | tous | `{appRole, wizard, folder, portable, bases, binaries: {linux, windows}}` : ce que l'assistant peut copier |
| `GET /install/targets` | principale | dossiers (`path`, `bases`, `exists`, `writable`), lecteurs amovibles (`label`, `device`, `path`, `fs`, `freeBytes`, `totalBytes`) et le défaut |
| `POST /install/check` | principale | valide un corps partiel sans écrire et sans secret ; `{ok, target, warnings: [{code, detail}]}` |
| `POST /install` | principale | lance l'assistant comme une tâche : 202 `{job, kind: "install"}` |
| `GET /jobs/{j}` | tous | `{id, kind, state, progress, stage, result, error}` d'une tâche (404 si inconnue) |
| `POST /jobs/{j}/launch` | principale | lance la copie qu'a écrite la tâche terminée (le client n'envoie aucun chemin) : 202 `{launched: true}` |
| `POST /bases/scan` | principale | corps `{path?}` : cherche dans un dossier ou les lieux habituels, joint le trouvé au catalogue et le liste |
| `GET`, `PUT /bases/{b}/settings` | tous | alias, nom affiché et limite d'échecs ; `PUT` seulement si `editable` |

## POST /install {#install}

```text
{ "target": {"kind": "folder" | "removable", "path": "<dossier absolu>"},
  "os": "linux" | "windows" | "both", "overwriteBinaries": false,
  "mode", "preset", "encrypted", "sensitive",       // comme POST /bases
  "name", "owner", "alias", "theme", "displayName", "displayNameAck",
  "passphrase": "<base64>",                         // niveaux chiffrés, lue dans un tampon verrouillé
  "duress": {"passphrase": "<base64>", "action": "decoy" | "wipe"},
  "maxFailures": 5 }                                // 0 à 50
```

Mêmes règles et erreurs que `POST /bases`. La base est créée, sauvegardée et refermée aussitôt ; rien n'est enregistré comme ouvert. Une tâche qui échoue supprime ce qu'elle a écrit. Une tâche à la fois.

## L'événement job {#job}

La tâche émet `job {id, kind, state, progress, stage}` sur `GET /api/v1/events` :

| Membre | Valeurs |
|---|---|
| `state` | `running`, `done`, `failed` (le dernier événement est l'un des deux derniers) |
| `progress` | 0 à 100 |
| `stage` | `folder`, `linux`, `windows`, `base`, `key` (la dérivation Argon2id, bases chiffrées seulement), `sync` |

`GET /jobs/{j}` ajoute `result {target, binaries: [{os, path, skipped}], base: {alias, displayName, mode, level, folder}, launch}` une fois finie, et `error` (la forme habituelle, `info.stage` pour un échec d'E/S, jamais un chemin ni un secret) en cas d'échec. Seule la dernière tâche d'installation est conservée jusqu'à la fin de l'application.

## Réglages {#settings}

`GET /bases/{b}/settings` donne `{alias, displayName, maxFailures, editable, lockReason}` (il marche aussi sur une base verrouillée). `PUT` prend `{alias?, displayName? (texte ou null), displayNameAck?, maxFailures?}` et répond la nouvelle forme du `GET`.

## Erreurs {#errors}

| Statut | Code | Quand |
|---|---|---|
| 400 | `install.invalid_target` | une cible non absolue, non inscriptible, hors des lecteurs amovibles listés, ou un chemin de recherche qui n'est pas un dossier lisible |
| 400 | `install.invalid_alias`, `storage.invalid_spec` | un alias ou une limite d'échecs refusés |
| 403 | `install.role_refused` | une route réservée à la principale appelée depuis un autre rôle |
| 403 | `install.settings_locked` | un changement de réglages depuis le rôle principale |
| 403 | `storage.read_only` | réglages d'une ouverture en lecture seule |
| 404 | `server.not_found`, `api.base_not_found` | tâche ou base inconnue |
| 409 | `install.busy` | une installation tourne déjà |
| 409 | `install.binary_missing` | la charge du système demandé est absente (`info.detail` : `linux` ou `windows`) |
| 409 | `install.launch_refused` | la tâche n'est pas une installation terminée, ou son binaire a disparu |
| 409 | `install.alias_taken`, `install.not_sealed` | un renommage vers un alias pris ; réglages d'une base Ouverte |
| 410 | `install.base_destroyed` | la base s'est autodétruite |
| 423 | `api.base_locked` | réglages d'une base verrouillée |
| 500 | `install.io` | une copie ou une écriture a échoué (aucun détail envoyé) |
