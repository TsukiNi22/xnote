+++
title = "Local server"
summary = "How the local server listens, who it lets in and what protects the browser session."
section = "reference"
order = 1
keywords = "server local 127.0.0.1 ticket cookie session host origin csp cors sse events security port rebinding"
+++

The UI is a web page served by xnote itself, on this machine only.

## Listening {#listen}

- The server binds `127.0.0.1` (never another address) on a random port, or the one of `--port`.
- The window, or the printed address, is `http://127.0.0.1:<port>/?ticket=<random>`.
- The ticket is 32 random bytes, valid 30 seconds, compared in constant time and dead after its first use, right or wrong. It is answered with `302` to `/` and the cookie `xn_session` (`HttpOnly`, `SameSite=Strict`, `Path=/`).
- At most 3 event streams are open at once (`GET /api/v1/events`, a heartbeat every 15 seconds).

## Checks on every request {#checks}

| Order | Check | Refused with |
|---|---|---|
| 1 | `Host` is exactly `127.0.0.1:<port>` or `localhost:<port>` (DNS rebinding) | 403 `server.bad_host` |
| 2 | method is `GET`, `POST`, `PUT`, `PATCH` or `DELETE` | 405 `server.method_not_allowed` |
| 3 | valid session cookie | 401 `server.unauthorized` |
| 4 | `Origin` matches on every write, `null` refused; `Sec-Fetch-Site` is `same-origin` or `none` when sent | 403 `server.bad_origin` |
| 5 | `Content-Length` at most 8 MiB | 413 `server.payload_too_large` |
| 6 | `Content-Type` is `application/json` on a body | 415 `server.unsupported_media` |

## Headers of every answer {#headers}

| Header | Value |
|---|---|
| `Content-Security-Policy` | `default-src 'self'`: no inline script or style, no object, no framing |
| `X-Content-Type-Options` | `nosniff` |
| `X-Frame-Options` | `DENY` |
| `Referrer-Policy` | `no-referrer` |
| `Cache-Control` | `no-store` (the embedded UI assets use `no-cache` with a SHA-256 `ETag`) |

No CORS header is ever sent: no other site can read the API.

## Serving the UI {#ui}

The web UI is packed in the binary (gzip, served from memory). `--web-dir <folder>` serves a folder instead, at each request, with `no-store`: hidden files, `tests/`, links out of the folder and files over 32 MiB are refused.
