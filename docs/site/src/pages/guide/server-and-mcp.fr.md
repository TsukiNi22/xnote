+++
title = "Mode serveur et MCP"
summary = "Utiliser xnote depuis un autre appareil, ou laisser une IA lire et écrire."
section = "guide"
order = 24
keywords = "server lan tailscale phone pairing qr mcp ai assistant inbox serveur téléphone appairage"
+++

## Mode serveur {#server}

```bash
xnote serve --lan        # ou --tailscale, ou --bind <adresse>
```

xnote affiche un code court (et un QR code dans le terminal). L'appareil ouvre l'adresse, saisit le code, et tout ce qui passe entre eux est chiffré dans la page (appairage CPace puis XChaCha20-Poly1305), sans certificat. 8 appareils au plus ; ils sont listés et révocables dans les réglages. La page est effacée quand le serveur ne répond plus.

Un appareil ne baisse pas votre protection de lui-même : lancer des outils sur cet ordinateur (programmes OSINT, installation et lancement d'une base) et rendre la route réseau moins privée (Tor, puis SOCKS5, puis directe) sont refusés tant que vous ne l'autorisez pas, appareil par appareil, dans Réglages > Serveur sur l'ordinateur qui exécute xnote (ou sur l'écran d'association pour le prochain appareil). Les deux droits sont désactivés par défaut, et en retirer un arrête l'outil qu'il faisait tourner.

La protection d'une base ne se baisse que sur l'ordinateur : un appareil associé ne peut ni augmenter la limite d'autodestruction ni la retirer, ni déplacer le contenu d'une base vers une base moins protégée, et son écran Coffre ne propose pas de verrouillage automatique plus long. Rendre une base plus stricte ou verrouiller plus tôt reste possible depuis l'appareil.

> [!WARNING]
> La page elle-même voyage en HTTP simple : qui contrôle le réseau pourrait en servir une modifiée. Sur un réseau peu sûr, utilisez `--tailscale`. Les requêtes et fichiers de plus de 16 Mio sont refusés dans ce mode.

## Serveur MCP {#mcp}

Pour un assistant IA. Éteint à chaque lancement, activé depuis les réglages, sur cet ordinateur seulement, avec un nouveau jeton à chaque fois.

| Mode | Lit | Écrit |
|---|---|---|
| `read` | oui | non |
| `append` | non | directement |
| `propose` | non | dans la boîte de réception |
| `full-propose` | oui | dans la boîte de réception |
| `full` | oui | directement |

Toute écriture d'une IA est marquée `ai` dans l'historique, ses appels sont journalisés, et une proposition n'est appliquée que si vous l'acceptez.
