+++
title = "The link graph"
summary = "The graph of a base: what each category shows, filters, focus on a node, categories only and the limit for large bases."
section = "guide"
order = 13
keywords = "graph links nodes edges categories orphan missing journal section tag media filter around depth categories only limit"
+++

The graph draws the records of a base and what links them. It is read from the live records and the link index, so it is always the current state, and a deleted record never appears. Do not confuse it with the [project graph](page:graph) of this documentation.

## Categories {#categories}

| Category | Shows |
|---|---|
| `page` | pages with at least one link in or out |
| `orphan` | pages with no link |
| `missing` | pages that a link points to and that do not exist yet |
| `journal` | journal entries that a link starts from |
| `section` | one node per folder, linked to its pages |
| `tag` | one node per tag |
| `media` | files that a page embeds |
| other kinds | tasks, calendar events, templates, bookmarks, snippets and table rows, only when a link touches them |

Section, tag and media edges are drawn light. A Vault base has no graph.

## Using it {#use}

- Switch categories on and off in the legend.
- Focus on a node and its neighbours up to 3 links away.
- Categories only: one node per category with its count, and a category can be opened back to show its nodes.
- A big base is cut to 2 000 nodes by default (5 000 at most): the nearest to the focus first, then the most linked. The answer says when it cut, and still counts the whole graph.
- The graph is rebuilt after changes to the base.
