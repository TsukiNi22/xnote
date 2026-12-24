+++
title = "Network, links and searches"
summary = "Routes of the requests, link checks, web search and lookups."
section = "guide"
order = 23
keywords = "tor socks5 proxy network links reader web search osint searxng wikipedia réseau recherche liens"
+++

## Routes {#routes}

Every request of xnote goes direct, through a SOCKS5 proxy or through Tor (embedded in the static builds). Protected and sensitive bases ask before anything leaves; private and local addresses are refused.

## Links {#links}

A link can be checked (with the Internet Archive as a fallback) and read in a cleaned view without trackers.

## Web search and lookups {#search}

SearXNG, Wiktionary, Wikipedia, Openverse, Nominatim and the Wayback Machine. Lookups use the built-in checks and the external tools found on `PATH`, run without a shell; each answer is kept with its SHA-256.
