+++
title = "Calendar, tasks, journal and templates"
summary = "The Notebook content: the calendar, tasks and their filters, the one-entry-per-day journal, templates with variables, backlinks and the content languages."
section = "guide"
order = 10
keywords = "notebook calendar events tasks due priority done journal day mood templates variables title date week author backlinks bookmarks snippets content languages author"
+++

A Notebook base holds pages, a journal, tasks, calendar events, bookmarks, snippets, templates and files. Every record is checked when it is written. A Notebook base is always Open: it is never sealed. A read-only open refuses every write.

## Journal {#journal}

One entry per day: its id is the date (`2026-12-05`). It has a Markdown body, a mood from 0 (none) to 5, tags, and the tasks and events mentioned that day. A second entry for a day is refused (`storage.conflict`); moving an entry to another day is a create and a delete. The list filters by date range, tag and mood, newest first.

## Tasks {#tasks}

A task has a title, a done flag, a due day (none means someday), a priority from 1 (high) to 3 (low, 2 by default), tags, a page and a note. Checking a task sets its done date; unchecking removes it. The list filters by state, which can be combined:

| State | Means |
|---|---|
| `open` | not done |
| `overdue` | open, due before today |
| `today` | open, due today |
| `week` | open, due in the next 7 days |
| `later` | open, due after that |
| `someday` | open, no due day |
| `done` | done |

It also filters by tag, by page and by due range, and sorts by due day, priority, title or creation. There is no recurrence yet.

## Calendar {#calendar}

An event has a title, a start day, an optional last day (multi-day), an optional start and end time (no time means all day), a kind (`meeting`, `deadline`, `personal`, `travel`, `focus`), a note and tags. The calendar view reads a range of 366 days at most in one call: the events that overlap it, the tasks due in it and the journal days of it. Past 5 000 events or 5 000 tasks the latest are cut and the answer says so.

## Templates {#templates}

A template makes a page or a journal entry from a text with variables. Unknown variables stay as typed.

| Variable | Value |
|---|---|
| `{{title}}` | the title you give (the date for a journal entry without one) |
| `{{date}}` | the chosen day, else today |
| `{{time}}` | the chosen time, else the local time |
| `{{week}}` | the ISO week of the date, such as `2026-W49` |
| `{{author}}` | the writer |

A template can hold a text per content language. The `blank` template always exists; a new Notebook base also gets the starter templates. A page made from a template takes a free id from its title (`-2`, `-3`... when taken) and goes to the `Inbox` folder unless told otherwise. A journal entry made from a template for a day that already has one is refused, unless you choose to append: the text is added after a blank line. A dry run shows what would be written without writing it.

## Backlinks {#backlinks}

Any Notebook record shows what points to it: `[[links]]` in pages, tasks, events, bookmarks and snippets, mentions in the journal and the pages made from a template. A link to a page that does not exist yet still has backlinks, so the missing page is visible in the [graph](page:link-graph#categories).

## Content languages and author {#languages}

A base keeps its content languages (1 to 16, one default), what to show when a record has no text in the shown language (the default text, any text, or hide it) and the default author. They are stored in the base, shared by every user of the base, and survive a window with a wiped profile. Removing a language deletes no translation.

## Bookmarks and snippets {#others}

A bookmark takes `http` and `https` addresses only (`javascript:`, `data:` and `file:` are refused); its site is read from the address. The link preview stays empty until a later milestone. A snippet has a title, a syntax name and its code.
