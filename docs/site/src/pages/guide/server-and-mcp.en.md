+++
title = "Server mode and MCP"
summary = "Reach xnote from another device, or let an AI assistant read and write."
section = "guide"
order = 24
keywords = "server lan tailscale phone pairing qr mcp ai assistant inbox serveur téléphone appairage"
+++

## Server mode {#server}

```bash
xnote serve --lan        # or --tailscale, or --bind <address>
```

xnote shows a short code (and a QR code in the terminal). The device opens the address, types the code, and everything between them is encrypted inside the page (CPace pairing, then XChaCha20-Poly1305), without a certificate. At most 8 devices; they are listed and revocable in the settings. The page is wiped when the server stops answering. Installing a base and launching what was installed stay on the computer itself.

> [!WARNING]
> The page itself travels over plain HTTP: someone who controls the network could serve a changed one. Use `--tailscale` on a network you do not trust. Requests and files over 16 MiB are refused in this mode.

## MCP server {#mcp}

For an AI assistant. Off at every start, enabled from the settings, on this computer only, with a new token each time.

| Mode | Reads | Writes |
|---|---|---|
| `read` | yes | no |
| `append` | no | directly |
| `propose` | no | to the inbox |
| `full-propose` | yes | to the inbox |
| `full` | yes | directly |

Every write of an AI is tagged `ai` in the history, its calls are logged, and a proposal is applied only when you accept it.
