+++
title = "Réseau, liens et recherches"
summary = "Les routes des requêtes, la vérification des liens, la recherche web."
section = "guide"
order = 23
keywords = "tor socks5 proxy network links reader web search osint searxng wikipedia réseau recherche liens"
+++

## Routes {#routes}

Toute requête de xnote part en direct, par un proxy SOCKS5 ou par Tor (embarqué dans les versions statiques). Les bases protégées et sensibles demandent avant que quoi que ce soit sorte ; les adresses privées et locales sont refusées.

## Liens {#links}

Un lien peut être vérifié (avec l'Internet Archive en secours) et lu dans une vue nettoyée sans traqueurs.

## Recherche web et consultations {#search}

SearXNG, Wiktionnaire, Wikipédia, Openverse, Nominatim et la Wayback Machine. Les consultations utilisent les contrôles intégrés et les outils externes trouvés dans le `PATH`, lancés sans shell ; chaque réponse est gardée avec son SHA-256.
