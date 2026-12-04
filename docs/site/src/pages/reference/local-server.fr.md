+++
title = "Serveur local"
summary = "Comment le serveur local écoute, qui il laisse entrer et ce qui protège la session du navigateur."
keywords = "serveur local 127.0.0.1 ticket cookie session host origin csp cors sse événements sécurité port rebinding"
+++

L'interface est une page web servie par xnote lui-même, sur cette machine seulement.

## Écoute {#listen}

- Le serveur écoute `127.0.0.1` (jamais une autre adresse) sur un port au hasard, ou celui de `--port`.
- La fenêtre, ou l'adresse affichée, est `http://127.0.0.1:<port>/?ticket=<aléatoire>`.
- Le ticket fait 32 octets aléatoires, valable 30 secondes, comparé en temps constant et mort après sa première utilisation, bonne ou mauvaise. Il reçoit un `302` vers `/` et le cookie `xn_session` (`HttpOnly`, `SameSite=Strict`, `Path=/`).
- 3 flux d'événements au plus sont ouverts en même temps (`GET /api/v1/events`, un battement toutes les 15 secondes).

## Contrôles de chaque requête {#checks}

| Ordre | Contrôle | Refus |
|---|---|---|
| 1 | `Host` vaut exactement `127.0.0.1:<port>` ou `localhost:<port>` (DNS rebinding) | 403 `server.bad_host` |
| 2 | la méthode est `GET`, `POST`, `PUT`, `PATCH` ou `DELETE` | 405 `server.method_not_allowed` |
| 3 | cookie de session valide | 401 `server.unauthorized` |
| 4 | `Origin` correct sur chaque écriture, `null` refusé ; `Sec-Fetch-Site` vaut `same-origin` ou `none` quand il est envoyé | 403 `server.bad_origin` |
| 5 | `Content-Length` de 8 Mio au plus | 413 `server.payload_too_large` |
| 6 | `Content-Type` vaut `application/json` sur un corps | 415 `server.unsupported_media` |

## En-têtes de chaque réponse {#headers}

| En-tête | Valeur |
|---|---|
| `Content-Security-Policy` | `default-src 'self'` : ni script ni style en ligne, ni objet, ni cadre |
| `X-Content-Type-Options` | `nosniff` |
| `X-Frame-Options` | `DENY` |
| `Referrer-Policy` | `no-referrer` |
| `Cache-Control` | `no-store` (les fichiers de l'interface embarquée utilisent `no-cache` avec un `ETag` SHA-256) |

Aucun en-tête CORS n'est envoyé : aucun autre site ne peut lire l'API.

## Servir l'interface {#ui}

L'interface web est empaquetée dans le binaire (gzip, servie depuis la mémoire). `--web-dir <dossier>` sert un dossier à la place, à chaque requête, avec `no-store` : fichiers cachés, `tests/`, liens hors du dossier et fichiers de plus de 32 Mio sont refusés.
