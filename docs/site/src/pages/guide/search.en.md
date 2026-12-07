+++
title = "Search"
summary = "Full-text search of a base: the palette, typos, tiers, completion, related records, search across bases and the index built in the background."
section = "guide"
order = 16
keywords = "search palette ctrl+k fts5 index typo fuzzy c2dmp phonetic prefix substring tiers bm25 completion related classify recents cross-base building progress rebuild"
+++

Every base has its own search index, inside its own SQLite file (FTS5). It is kept up to date by the database itself on every write (create, edit, delete, revert, restore, purge), so a search always sees the current records and never a deleted one.

## The palette {#palette}

`Ctrl+K` or `/` opens the palette. While you type, the server answers with one group per kind (pages, tasks, journal, bookmarks, snippets, tables and rows, media...), each with its count; `Tab` moves between the groups. The matched words are highlighted, `Right` takes the ghost completion of the last word, and a misspelled query gets a "did you mean". The preview of a record shows its related records.

| You type | Finds |
|---|---|
| `sensor` | the word, its prefix, inside a longer word, and close spellings (`sensr`) |
| `#hardware` | records with that tag |
| `in:pages sensor` | only that kind |
| `pain levain` | records with both words first; if none has both, the ones with some of them (the palette says so) |

## Order of the results {#tiers}

Results come in five tiers, best first: exact, prefix, word, substring, fuzzy (typos by c2dmp and the French phonetic key). Inside a tier, BM25 ranks them, with a bonus for the language of the base.

## Completion and proposals {#completion}

The search fields of the wiki, journal, bookmarks, snippets and tables propose the words of the base (`Up` / `Down`, `Tab` / `Enter`, `Esc`). The server can also complete titles, tags, people, sections and property values, find the records related to one, and propose a section and tags for a text being written.

## Across bases {#cross-base}

The palette also searches the other unlocked bases the window may see, one group per base. An Open base only sees the other Open bases; a sensitive base sees every unlocked base. A locked base is never searched. A row of another base asks you to open that base first.

## Index being built {#building}

A base made by an older xnote gets its index when it is first opened for writing: the upgrade itself takes a few seconds whatever the size, then the index is filled in the background between your requests (about 1 ms a record). Until it ends, search works on what is already indexed, and the palette says "the search index is still being built" with the progress. If xnote stops in the middle, the next open goes on where it stopped. A read-only open does not build it.
