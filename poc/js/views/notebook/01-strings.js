/* xnote POC - Notebook strings. EN + FR, both complete. Loaded before the views (see index.html, Notebook block). */
(function () {
    "use strict";

    const XN = window.XN;
    XN.i18n.register({
        en: {
            "nb.nav.home": "Home", "nb.nav.wiki": "Wiki", "nb.nav.graph": "Link graph", "nb.nav.templates": "Templates", "nb.nav.journal": "Journal", "nb.nav.tasks": "Tasks",
            "nb.nav.calendar": "Calendar", "nb.nav.media": "Media", "nb.nav.bookmarks": "Bookmarks", "nb.nav.snippets": "Snippets", "nb.nav.tables": "Tables",
            "search.section.pages": "Pages", "search.section.journal": "Journal", "search.section.tasks": "Tasks", "search.section.media": "Media", "search.section.bookmarks": "Bookmarks",
            "search.section.snippets": "Snippets", "search.section.tables": "Tables",
            "nb.palette.create": "Create the page \"{title}\"", "nb.palette.create_meta": "New wiki page",

            "nb.home.title": "Home", "nb.home.lead": "Your notes at a glance: today, the latest pages and what is coming.", "nb.home.today": "Today", "nb.home.nothing_due": "Nothing due today.",
            "nb.home.open_journal": "Open today's journal", "nb.home.write_journal": "Write today's journal", "nb.home.recent": "Recently edited", "nb.home.upcoming": "Coming up",
            "nb.home.pages": "Pages", "nb.home.open_tasks": "Open tasks", "nb.home.media": "Media", "nb.home.bookmarks": "Bookmarks", "nb.home.snippets": "Snippets", "nb.home.tables": "Tables",
            "nb.home.tip": "Tip: press Ctrl+K or / to search every page, task, media, bookmark and snippet of this base.",

            "nb.wiki.title": "Page title", "nb.wiki.lead": "Markdown pages linked with [[double brackets]]. Backlinks are computed for you.", "nb.wiki.new": "New page", "nb.wiki.filter": "Filter the pages",
            "nb.wiki.none": "No page matches.", "nb.wiki.missing": "Missing page", "nb.wiki.pinned": "Pinned", "nb.wiki.orphan": "Orphan", "nb.wiki.in_graph": "Show in the graph",
            "nb.wiki.updated": "Updated {date}", "nb.wiki.backlinks": "Backlinks", "nb.wiki.no_backlinks": "No page links here yet.", "nb.wiki.outgoing": "Links from this page",
            "nb.wiki.no_outgoing": "This page links nowhere.", "nb.wiki.outline": "Outline", "nb.wiki.no_outline": "No heading.", "nb.wiki.related": "Related pages", "nb.wiki.no_related": "Nothing related.",
            "nb.wiki.source": "Markdown source", "nb.wiki.insert_link": "Insert a link...", "nb.wiki.edit_hint": "Markdown: # titles, **bold**, [[Page]], - lists, > [!note] callouts, ~~~ code ~~~, ![](media:id).",
            "nb.wiki.saved": "Page saved (in memory)", "nb.wiki.not_found": "This page does not exist.",

            "nb.graph.lead": "Every page is a node, every [[link]] an edge. Drag the nodes, click one to open it.", "nb.graph.aria": "Link graph of the pages", "nb.graph.hint": "Drag a node to move it, click to select, double click to open.",
            "nb.graph.links": "{n} links", "nb.graph.local": "Around the selected page", "nb.graph.show_all": "Whole graph", "nb.graph.show_missing": "Show missing pages", "nb.graph.relayout": "Re-arrange",
            "nb.graph.legend.page": "Page", "nb.graph.legend.missing": "Missing page", "nb.graph.legend.orphan": "Orphan page",

            "nb.tpl.lead": "Start a page from a template: the variables are filled in for you.", "nb.tpl.use": "Use the template \"{name}\"", "nb.tpl.use_btn": "Use", "nb.tpl.page_title": "Title of the new page",
            "nb.tpl.untitled": "Untitled", "nb.tpl.sample_title": "New page",

            "nb.journal.lead": "One entry per day, a mood, and the tasks of the day.", "nb.journal.entry": "Journal entry", "nb.journal.placeholder": "What happened today?", "nb.journal.mood": "Mood",
            "nb.journal.empty": "No entry for this day.", "nb.journal.saved": "Entry saved (in memory)", "nb.journal.tasks_day": "Tasks due this day", "nb.journal.timeline": "Timeline",

            "nb.task.lead": "Tasks with a due date and a priority.", "nb.task.new_placeholder": "New task...", "nb.task.added": "Task added", "nb.task.search": "Search the tasks", "nb.task.filter": "Filter",
            "nb.task.sort": "Sort by", "nb.task.sort_due": "Due date", "nb.task.sort_priority": "Priority", "nb.task.sort_title": "Title",
            "nb.task.filter.open": "Open", "nb.task.filter.today": "Today", "nb.task.filter.overdue": "Overdue", "nb.task.filter.week": "This week", "nb.task.filter.done": "Done", "nb.task.filter.all": "All",
            "nb.task.state.overdue": "Overdue", "nb.task.state.today": "Today", "nb.task.state.week": "This week", "nb.task.state.later": "Later", "nb.task.state.someday": "No date", "nb.task.state.done": "Done",
            "nb.task.priority": "Priority", "nb.task.priority.1": "High", "nb.task.priority.2": "Normal", "nb.task.priority.3": "Low",
            "nb.task.due": "Due", "nb.task.no_due": "No due date", "nb.task.due_today": "today", "nb.task.due_tomorrow": "tomorrow", "nb.task.late_days": "{n} days late", "nb.task.empty": "No task here.",

            "nb.cal.lead": "Events, task due dates and journal days in one month view.", "nb.cal.prev": "Previous month", "nb.cal.next": "Next month", "nb.cal.new_event": "New event", "nb.cal.time": "Time",
            "nb.cal.added": "Event added", "nb.cal.nothing": "Nothing planned this day.", "nb.cal.all_day": "All day", "nb.cal.journal_entry": "Journal entry", "nb.cal.agenda": "Next 14 days",
            "nb.event.kind.meeting": "Meeting", "nb.event.kind.deadline": "Deadline", "nb.event.kind.personal": "Personal", "nb.event.kind.travel": "Travel",

            "nb.media.lead": "Images, GIFs, videos, audio, PDFs and 3D models, each with its viewer.", "nb.media.import": "Import", "nb.media.filter": "Media type", "nb.media.search": "Search the media",
            "nb.media.none": "No media matches.", "nb.media.note": "The files are drawn placeholders: xnote would store the real encrypted files and stream them to these viewers.",

            "nb.bm.lead": "Saved links with a cleaned reader view and an archived copy.", "nb.bm.add": "Add a bookmark", "nb.bm.open_original": "Open the original", "nb.bm.open_blocked": "External link not opened in the POC",
            "nb.bm.tab_reader": "Reader", "nb.bm.tab_details": "Details", "nb.bm.url": "Address", "nb.bm.site": "Site", "nb.bm.saved": "Saved", "nb.bm.archive": "Archive", "nb.bm.archived": "Page archived",
            "nb.bm.archived_on": "Archived on {date}", "nb.bm.not_archived": "Not archived", "nb.bm.fingerprint": "Fingerprint", "nb.bm.blocked": "Trackers and scripts removed", "nb.bm.blocked_n": "{n} blocked",
            "nb.bm.proxy": "Proxy", "nb.bm.proxy_none": "None (direct connection)", "nb.bm.sensitive_off": "Sensitive mode: the page preview is not loaded automatically.", "nb.bm.load_anyway": "Load the preview",

            "nb.snip.lead": "Code snippets with syntax highlighting and a copy button.", "nb.snip.new": "New snippet", "nb.snip.search": "Search the snippets", "nb.snip.title": "Title", "nb.snip.lang": "Language",
            "nb.snip.code": "Code", "nb.snip.untitled": "Untitled snippet", "nb.snip.lines": "{n} lines",

            "nb.table.lead": "Notion-like tables: typed columns, filters, sorts, and table / cards / kanban views.", "nb.table.rows": "{n} rows", "nb.table.rows_shown": "{shown} of {total} rows shown",
            "nb.table.views": "Views", "nb.table.new_view": "New view", "nb.table.view_name": "Name of the view", "nb.table.view_type": "Kind of view",
            "nb.table.view.table": "Table", "nb.table.view.cards": "Cards", "nb.table.view.kanban": "Kanban",
            "nb.table.filter": "Filter", "nb.table.sort": "Sort", "nb.table.filter_by": "Filter by this column", "nb.table.add_filter": "Add a filter", "nb.table.add_sort": "Add a sort",
            "nb.table.column": "Column", "nb.table.operator": "Operator", "nb.table.value": "Value", "nb.table.direction": "Direction", "nb.table.dir.asc": "Ascending", "nb.table.dir.desc": "Descending",
            "nb.table.sort_asc": "Sort ascending", "nb.table.sort_desc": "Sort descending", "nb.table.delete_col": "Delete the column",
            "nb.table.op.contains": "contains", "nb.table.op.eq": "equals", "nb.table.op.neq": "is not", "nb.table.op.gt": "greater than", "nb.table.op.gte": "at least", "nb.table.op.lt": "less than",
            "nb.table.op.lte": "at most", "nb.table.op.empty": "is empty", "nb.table.op.notempty": "is not empty", "nb.table.op.is": "is", "nb.table.op.before": "before", "nb.table.op.after": "after",
            "nb.table.op.has": "has", "nb.table.op.hasnot": "does not have", "nb.table.bool.true": "Checked", "nb.table.bool.false": "Unchecked",
            "nb.table.new_column": "New column", "nb.table.col_name": "Column name", "nb.table.col_type": "Type", "nb.table.col_options": "Options (comma separated, for select types)", "nb.table.options_hint": "A, B, C",
            "nb.table.untitled_col": "Column", "nb.table.type.text": "Text", "nb.table.type.number": "Number", "nb.table.type.select": "Select", "nb.table.type.multiselect": "Multi-select",
            "nb.table.type.date": "Date", "nb.table.type.checkbox": "Checkbox", "nb.table.type.url": "Link", "nb.table.type.rating": "Rating",
            "nb.table.new_row": "New row", "nb.table.new_item": "New item", "nb.table.add_card": "Add a card", "nb.table.group_by": "Group by", "nb.table.no_value": "No value",
            "nb.table.need_select": "The kanban view needs a column of type Select.", "nb.table.remove_value": "Remove this value", "nb.table.open_link": "Open the link", "nb.table.sum": "Sum",
        },
        fr: {
            "nb.nav.home": "Accueil", "nb.nav.wiki": "Wiki", "nb.nav.graph": "Graphe des liens", "nb.nav.templates": "Modèles", "nb.nav.journal": "Journal", "nb.nav.tasks": "Tâches",
            "nb.nav.calendar": "Calendrier", "nb.nav.media": "Médias", "nb.nav.bookmarks": "Favoris", "nb.nav.snippets": "Extraits de code", "nb.nav.tables": "Tableaux",
            "search.section.pages": "Pages", "search.section.journal": "Journal", "search.section.tasks": "Tâches", "search.section.media": "Médias", "search.section.bookmarks": "Favoris",
            "search.section.snippets": "Extraits", "search.section.tables": "Tableaux",
            "nb.palette.create": "Créer la page « {title} »", "nb.palette.create_meta": "Nouvelle page du wiki",

            "nb.home.title": "Accueil", "nb.home.lead": "Vos notes d'un coup d'œil : aujourd'hui, les dernières pages et ce qui arrive.", "nb.home.today": "Aujourd'hui", "nb.home.nothing_due": "Rien à rendre aujourd'hui.",
            "nb.home.open_journal": "Ouvrir le journal du jour", "nb.home.write_journal": "Écrire le journal du jour", "nb.home.recent": "Modifiées récemment", "nb.home.upcoming": "À venir",
            "nb.home.pages": "Pages", "nb.home.open_tasks": "Tâches ouvertes", "nb.home.media": "Médias", "nb.home.bookmarks": "Favoris", "nb.home.snippets": "Extraits", "nb.home.tables": "Tableaux",
            "nb.home.tip": "Astuce : Ctrl+K ou / cherche dans toutes les pages, tâches, médias, favoris et extraits de cette base.",

            "nb.wiki.title": "Titre de la page", "nb.wiki.lead": "Des pages Markdown reliées par des [[doubles crochets]]. Les rétroliens sont calculés pour vous.", "nb.wiki.new": "Nouvelle page", "nb.wiki.filter": "Filtrer les pages",
            "nb.wiki.none": "Aucune page ne correspond.", "nb.wiki.missing": "Page manquante", "nb.wiki.pinned": "Épinglée", "nb.wiki.orphan": "Orpheline", "nb.wiki.in_graph": "Voir dans le graphe",
            "nb.wiki.updated": "Modifiée le {date}", "nb.wiki.backlinks": "Rétroliens", "nb.wiki.no_backlinks": "Aucune page ne pointe ici pour l'instant.", "nb.wiki.outgoing": "Liens de cette page",
            "nb.wiki.no_outgoing": "Cette page ne mène nulle part.", "nb.wiki.outline": "Plan", "nb.wiki.no_outline": "Aucun titre.", "nb.wiki.related": "Pages liées", "nb.wiki.no_related": "Rien de lié.",
            "nb.wiki.source": "Source Markdown", "nb.wiki.insert_link": "Insérer un lien...", "nb.wiki.edit_hint": "Markdown : # titres, **gras**, [[Page]], - listes, > [!note] encadrés, ~~~ code ~~~, ![](media:id).",
            "nb.wiki.saved": "Page enregistrée (en mémoire)", "nb.wiki.not_found": "Cette page n'existe pas.",

            "nb.graph.lead": "Chaque page est un nœud, chaque [[lien]] une arête. Déplacez les nœuds, cliquez pour ouvrir.", "nb.graph.aria": "Graphe des liens entre les pages", "nb.graph.hint": "Glissez un nœud pour le déplacer, cliquez pour le sélectionner, double-cliquez pour l'ouvrir.",
            "nb.graph.links": "{n} liens", "nb.graph.local": "Autour de la page sélectionnée", "nb.graph.show_all": "Graphe entier", "nb.graph.show_missing": "Afficher les pages manquantes", "nb.graph.relayout": "Réorganiser",
            "nb.graph.legend.page": "Page", "nb.graph.legend.missing": "Page manquante", "nb.graph.legend.orphan": "Page orpheline",

            "nb.tpl.lead": "Démarrez une page depuis un modèle : les variables sont remplies pour vous.", "nb.tpl.use": "Utiliser le modèle « {name} »", "nb.tpl.use_btn": "Utiliser", "nb.tpl.page_title": "Titre de la nouvelle page",
            "nb.tpl.untitled": "Sans titre", "nb.tpl.sample_title": "Nouvelle page",

            "nb.journal.lead": "Une entrée par jour, une humeur, et les tâches du jour.", "nb.journal.entry": "Entrée du journal", "nb.journal.placeholder": "Que s'est-il passé aujourd'hui ?", "nb.journal.mood": "Humeur",
            "nb.journal.empty": "Aucune entrée pour ce jour.", "nb.journal.saved": "Entrée enregistrée (en mémoire)", "nb.journal.tasks_day": "Tâches à rendre ce jour", "nb.journal.timeline": "Chronologie",

            "nb.task.lead": "Des tâches avec une échéance et une priorité.", "nb.task.new_placeholder": "Nouvelle tâche...", "nb.task.added": "Tâche ajoutée", "nb.task.search": "Chercher dans les tâches", "nb.task.filter": "Filtre",
            "nb.task.sort": "Trier par", "nb.task.sort_due": "Échéance", "nb.task.sort_priority": "Priorité", "nb.task.sort_title": "Titre",
            "nb.task.filter.open": "Ouvertes", "nb.task.filter.today": "Aujourd'hui", "nb.task.filter.overdue": "En retard", "nb.task.filter.week": "Cette semaine", "nb.task.filter.done": "Faites", "nb.task.filter.all": "Toutes",
            "nb.task.state.overdue": "En retard", "nb.task.state.today": "Aujourd'hui", "nb.task.state.week": "Cette semaine", "nb.task.state.later": "Plus tard", "nb.task.state.someday": "Sans date", "nb.task.state.done": "Faites",
            "nb.task.priority": "Priorité", "nb.task.priority.1": "Haute", "nb.task.priority.2": "Normale", "nb.task.priority.3": "Basse",
            "nb.task.due": "Échéance", "nb.task.no_due": "Sans échéance", "nb.task.due_today": "aujourd'hui", "nb.task.due_tomorrow": "demain", "nb.task.late_days": "{n} jours de retard", "nb.task.empty": "Aucune tâche ici.",

            "nb.cal.lead": "Événements, échéances de tâches et jours de journal dans une vue mensuelle.", "nb.cal.prev": "Mois précédent", "nb.cal.next": "Mois suivant", "nb.cal.new_event": "Nouvel événement", "nb.cal.time": "Heure",
            "nb.cal.added": "Événement ajouté", "nb.cal.nothing": "Rien de prévu ce jour.", "nb.cal.all_day": "Toute la journée", "nb.cal.journal_entry": "Entrée du journal", "nb.cal.agenda": "14 prochains jours",
            "nb.event.kind.meeting": "Réunion", "nb.event.kind.deadline": "Échéance", "nb.event.kind.personal": "Personnel", "nb.event.kind.travel": "Voyage",

            "nb.media.lead": "Images, GIF, vidéos, audio, PDF et modèles 3D, chacun avec sa visionneuse.", "nb.media.import": "Importer", "nb.media.filter": "Type de média", "nb.media.search": "Chercher dans les médias",
            "nb.media.none": "Aucun média ne correspond.", "nb.media.note": "Les fichiers sont des images dessinées : xnote stockerait les vrais fichiers chiffrés et les enverrait à ces visionneuses.",

            "nb.bm.lead": "Des liens enregistrés avec une vue lecture nettoyée et une copie archivée.", "nb.bm.add": "Ajouter un favori", "nb.bm.open_original": "Ouvrir l'original", "nb.bm.open_blocked": "Lien externe non ouvert dans le POC",
            "nb.bm.tab_reader": "Lecture", "nb.bm.tab_details": "Détails", "nb.bm.url": "Adresse", "nb.bm.site": "Site", "nb.bm.saved": "Enregistré", "nb.bm.archive": "Archive", "nb.bm.archived": "Page archivée",
            "nb.bm.archived_on": "Archivée le {date}", "nb.bm.not_archived": "Non archivée", "nb.bm.fingerprint": "Empreinte", "nb.bm.blocked": "Traqueurs et scripts retirés", "nb.bm.blocked_n": "{n} bloqués",
            "nb.bm.proxy": "Proxy", "nb.bm.proxy_none": "Aucun (connexion directe)", "nb.bm.sensitive_off": "Mode sensible : l'aperçu de la page n'est pas chargé automatiquement.", "nb.bm.load_anyway": "Charger l'aperçu",

            "nb.snip.lead": "Des extraits de code avec coloration syntaxique et bouton de copie.", "nb.snip.new": "Nouvel extrait", "nb.snip.search": "Chercher dans les extraits", "nb.snip.title": "Titre", "nb.snip.lang": "Langage",
            "nb.snip.code": "Code", "nb.snip.untitled": "Extrait sans titre", "nb.snip.lines": "{n} lignes",

            "nb.table.lead": "Des tableaux façon Notion : colonnes typées, filtres, tris, et vues tableau / cartes / kanban.", "nb.table.rows": "{n} lignes", "nb.table.rows_shown": "{shown} lignes affichées sur {total}",
            "nb.table.views": "Vues", "nb.table.new_view": "Nouvelle vue", "nb.table.view_name": "Nom de la vue", "nb.table.view_type": "Type de vue",
            "nb.table.view.table": "Tableau", "nb.table.view.cards": "Cartes", "nb.table.view.kanban": "Kanban",
            "nb.table.filter": "Filtre", "nb.table.sort": "Tri", "nb.table.filter_by": "Filtrer sur cette colonne", "nb.table.add_filter": "Ajouter un filtre", "nb.table.add_sort": "Ajouter un tri",
            "nb.table.column": "Colonne", "nb.table.operator": "Opérateur", "nb.table.value": "Valeur", "nb.table.direction": "Sens", "nb.table.dir.asc": "Croissant", "nb.table.dir.desc": "Décroissant",
            "nb.table.sort_asc": "Trier par ordre croissant", "nb.table.sort_desc": "Trier par ordre décroissant", "nb.table.delete_col": "Supprimer la colonne",
            "nb.table.op.contains": "contient", "nb.table.op.eq": "égal à", "nb.table.op.neq": "n'est pas", "nb.table.op.gt": "supérieur à", "nb.table.op.gte": "au moins", "nb.table.op.lt": "inférieur à",
            "nb.table.op.lte": "au plus", "nb.table.op.empty": "est vide", "nb.table.op.notempty": "n'est pas vide", "nb.table.op.is": "est", "nb.table.op.before": "avant", "nb.table.op.after": "après",
            "nb.table.op.has": "contient", "nb.table.op.hasnot": "ne contient pas", "nb.table.bool.true": "Coché", "nb.table.bool.false": "Non coché",
            "nb.table.new_column": "Nouvelle colonne", "nb.table.col_name": "Nom de la colonne", "nb.table.col_type": "Type", "nb.table.col_options": "Options (séparées par des virgules, pour les types sélection)", "nb.table.options_hint": "A, B, C",
            "nb.table.untitled_col": "Colonne", "nb.table.type.text": "Texte", "nb.table.type.number": "Nombre", "nb.table.type.select": "Sélection", "nb.table.type.multiselect": "Sélection multiple",
            "nb.table.type.date": "Date", "nb.table.type.checkbox": "Case à cocher", "nb.table.type.url": "Lien", "nb.table.type.rating": "Note",
            "nb.table.new_row": "Nouvelle ligne", "nb.table.new_item": "Nouvel élément", "nb.table.add_card": "Ajouter une carte", "nb.table.group_by": "Grouper par", "nb.table.no_value": "Sans valeur",
            "nb.table.need_select": "La vue kanban demande une colonne de type Sélection.", "nb.table.remove_value": "Retirer cette valeur", "nb.table.open_link": "Ouvrir le lien", "nb.table.sum": "Somme",
        },
    });
})();
