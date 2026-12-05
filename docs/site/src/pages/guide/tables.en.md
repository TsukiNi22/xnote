+++
title = "Tables"
summary = "Typed tables: the 11 column types, the table, cards, kanban and calendar views, filters, sorts, groups, sums, changing a column type safely and the 20 000 row limit."
section = "guide"
order = 12
keywords = "tables rows columns types text number select multiselect person date checkbox rating url relation file views table cards kanban calendar filters sorts group sum summaries 20000 dry run"
+++

A table is a set of typed columns and rows, like a spreadsheet that checks what you type. Each row is its own record, so a table of 10 000 rows keeps small revisions and one history per row. A table holds 20 000 rows at most.

## Column types {#types}

| Type | Holds |
|---|---|
| `text` | text, one per content language if you want |
| `number` | a finite number |
| `select` | one choice |
| `multiselect` | several choices |
| `person` | a name |
| `date` | a real day |
| `checkbox` | yes or no |
| `rating` | 0 to 5 |
| `url` | an `http` or `https` address |
| `relation` | pages, or rows of another table |
| `file` | media of the base |

A cell that does not fit its column is refused (`notebook.table_cell`). The first column is the title and cannot be hidden, deleted or retyped. A relation or file whose target is missing is kept and shown as missing, like a `[[link]]`.

## Views {#views}

| View | Shows |
|---|---|
| table | rows and columns, with summaries under it |
| cards | one card per row with a cover from a file column |
| kanban | lanes from a select, multiselect, person, checkbox or rating column |
| calendar | rows on a date column |

A view stores its filters (all must match), sorts, grouping, column order, hidden columns, widths and sums. The search text, the folded groups and the scroll are not stored.

## Filters, sorts, groups and sums {#query}

The server does the work, so the page only loads what it shows. Operators depend on the type: `contains`, `eq`, `neq` and `empty` for text; `gt`, `lt` for numbers and ratings; `is`, `has`, `hasnot` for choices; `before` and `after` for dates, which also take `today`, `today+7`, `today-3`. Text compares without case or accents. A sort is stable and puts empty values last. A multiselect row counts in each of its groups. Sums per column: `sum`, `average`, `min`, `max`, `count` for numbers; `average` and `count` for ratings; `checked` for checkboxes; `earliest` and `latest` for dates; `count`, `unique` and `empty` for the rest. They cover the whole filtered view, not only the page shown.

## Changing a column {#columns}

Changing a type converts every cell through its text. Before it writes, a dry run counts the values that would be lost and shows 5 examples, so you can confirm. A column delete removes its cells and every use of it in the views. Renaming a choice renames it in every cell, and merges it with an existing one. These changes are one all-or-nothing operation.

## Delete and restore {#delete}

Deleting a table deletes its rows with it; restoring it brings them back, from the [trash](page:history-and-trash#trash). A table made by an older version with its rows inside is split into row records when opened.

## Limits {#limits}

- 20 000 rows per table, 100 values per multiselect, relation or file cell, 16 KiB per text cell.
- The row search and the export of a table wait for later milestones.
