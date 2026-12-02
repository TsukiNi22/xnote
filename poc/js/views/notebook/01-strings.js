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

            "nb.graph.lead": "Pages in front, their sections below, tags and media at the back. Click a node to see its links.", "nb.graph.aria": "Link graph of the wiki", "nb.graph.hint": "Click or Tab to a node to select it, double click or Enter to open it.",
            "nb.graph.local": "Focus the neighbours", "nb.graph.show_all": "Whole graph", "nb.graph.relayout": "Re-arrange",
            "nb.graph.mode": "View", "nb.graph.mode.layers": "Layers (3D)", "nb.graph.mode.flat": "Flat (2D)", "nb.graph.layers": "Visible layers", "nb.graph.layer": "Layer",
            "nb.graph.layer.0": "Pages", "nb.graph.layer.1": "Sections", "nb.graph.layer.2": "Tags and media",
            "nb.graph.turn_left": "Turn left", "nb.graph.turn_right": "Turn right", "nb.graph.tilt_up": "Tilt more", "nb.graph.tilt_down": "Tilt less",
            "nb.graph.legend": "Kinds of nodes shown", "nb.graph.legend.page": "Page", "nb.graph.legend.orphan": "Orphan page", "nb.graph.legend.missing": "Missing page", "nb.graph.legend.section": "Section", "nb.graph.legend.tag": "Tag", "nb.graph.legend.media": "Media",
            "nb.graph.gesture": "Drag to turn (Shift + drag to pan), drag a node to move it, wheel to zoom. On a node: arrows go to the next one, Ctrl + arrows move it, Enter opens, + and - zoom, 0 fits, q e w s turn and tilt.",
            "nb.graph.selection": "Selection", "nb.graph.kind": "Kind", "nb.graph.pick": "Nothing selected", "nb.graph.links_k": "Links", "nb.graph.count": "{n} nodes, {e} links",

            "nb.tpl.lead": "Start a page from a template: the variables are filled in for you.", "nb.tpl.use": "Use the template \"{name}\"", "nb.tpl.use_btn": "Use", "nb.tpl.page_title": "Title of the new page",
            "nb.tpl.untitled": "Untitled", "nb.tpl.sample_title": "New page",

            "nb.task.lead": "Tasks with a due date and a priority.", "nb.task.new_placeholder": "New task...", "nb.task.added": "Task added", "nb.task.search": "Search the tasks", "nb.task.filter": "Filter",
            "nb.task.sort": "Sort by", "nb.task.sort_due": "Due date", "nb.task.sort_priority": "Priority", "nb.task.sort_title": "Title",
            "nb.task.filter.open": "Open", "nb.task.filter.today": "Today", "nb.task.filter.overdue": "Overdue", "nb.task.filter.week": "This week", "nb.task.filter.done": "Done", "nb.task.filter.all": "All",
            "nb.task.state.overdue": "Overdue", "nb.task.state.today": "Today", "nb.task.state.week": "This week", "nb.task.state.later": "Later", "nb.task.state.someday": "No date", "nb.task.state.done": "Done",
            "nb.task.priority": "Priority", "nb.task.priority.1": "High", "nb.task.priority.2": "Normal", "nb.task.priority.3": "Low",
            "nb.task.due": "Due", "nb.task.no_due": "No due date", "nb.task.due_today": "today", "nb.task.due_tomorrow": "tomorrow", "nb.task.late_days": "{n} days late", "nb.task.empty": "No task here.",

            "nb.media.lead": "Images, GIFs, videos, audio, PDFs and 3D models, each with its viewer.", "nb.media.import": "Import", "nb.media.filter": "Media type", "nb.media.search": "Search the media",
            "nb.media.none": "No media matches.", "nb.media.note": "The files are drawn placeholders: xnote would store the real encrypted files and stream them to these viewers.",

            "nb.bm.lead": "Saved links with a cleaned reader view and an archived copy.", "nb.bm.add": "Add a bookmark", "nb.bm.open_original": "Open the original", "nb.bm.open_blocked": "External link not opened in the POC",
            "nb.bm.tab_reader": "Reader", "nb.bm.tab_details": "Details", "nb.bm.url": "Address", "nb.bm.site": "Site", "nb.bm.saved": "Saved", "nb.bm.archive": "Archive", "nb.bm.archived": "Page archived",
            "nb.bm.archived_on": "Archived on {date}", "nb.bm.not_archived": "Not archived", "nb.bm.fingerprint": "Fingerprint", "nb.bm.blocked": "Trackers and scripts removed", "nb.bm.blocked_n": "{n} blocked",
            "nb.bm.proxy": "Proxy", "nb.bm.proxy_none": "None (direct connection)", "nb.bm.sensitive_off": "Sensitive mode: the page preview is not loaded automatically.", "nb.bm.load_anyway": "Load the preview",

            "nb.snip.lead": "Code snippets with syntax highlighting and a copy button.", "nb.snip.new": "New snippet", "nb.snip.search": "Search the snippets", "nb.snip.title": "Title", "nb.snip.lang": "Language",
            "nb.snip.code": "Code", "nb.snip.untitled": "Untitled snippet", "nb.snip.lines": "{n} lines",

            "nb.table.rows": "{n} rows",

            "nb.nav.web_short": "Web search",

            "nb.tpl.search": "Search the templates", "nb.tpl.count": "{n} template(s)", "nb.tpl.help": "You can rename the page later.",
            "nb.task.new": "New task", "nb.task.count": "{n} task(s)", "nb.task.col_done": "Done",
            "nb.task.col_title": "Task", "nb.task.empty_text": "Nothing matches these filters.", "nb.task.show_all": "Show all tasks",
            "nb.task.delete_title": "Delete \"{title}\"?", "nb.task.delete_text": "The task is removed from every list and from the calendar.", "nb.task.deleted": "Task deleted",

            "nb.media.count": "{n} file(s)",
            "nb.media.none_text": "Change the type filter or import a file.", "nb.bm.search": "Search the bookmarks", "nb.bm.count": "{n} bookmark(s)",
            "nb.bm.archived_short": "Archived", "nb.bm.archive_now": "Archive now", "nb.bm.none": "No bookmark yet",
            "nb.bm.none_text": "Save a link to read it later, even offline.", "nb.bm.delete_hint": "Removing a bookmark also removes its archive.", "nb.bm.delete_title": "Delete \"{title}\"?",
            "nb.bm.delete_text": "The bookmark and its archived copy are removed.", "nb.bm.deleted": "Bookmark deleted", "nb.snip.count": "{n} snippet(s)",
            "nb.snip.none": "No snippet yet", "nb.snip.none_text": "Keep the commands and code you reuse, with a copy button.", "nb.snip.lines_k": "Length",
            "nb.snip.delete_hint": "Deleting a snippet cannot be undone.", "nb.snip.delete_title": "Delete \"{title}\"?", "nb.snip.delete_text": "The snippet is removed.",
            "nb.snip.deleted": "Snippet deleted",

            "search.scope_tag": "Scope {prefix}", "search.tip_tag": "# filters by tag.", "search.tip_scope": "{prefix} + text searches the web (sent on Enter only).", "search.none_title": "No result",
        },
        fr: {
            "nb.nav.home": "Accueil", "nb.nav.wiki": "Wiki", "nb.nav.graph": "Graphe des liens", "nb.nav.templates": "Modèles", "nb.nav.journal": "Journal", "nb.nav.tasks": "Tâches",
            "nb.nav.calendar": "Calendrier", "nb.nav.media": "Médias", "nb.nav.bookmarks": "Favoris", "nb.nav.snippets": "Extraits de code", "nb.nav.tables": "Tableaux",
            "search.section.pages": "Pages", "search.section.journal": "Journal", "search.section.tasks": "Tâches", "search.section.media": "Médias", "search.section.bookmarks": "Favoris",
            "search.section.snippets": "Extraits", "search.section.tables": "Tableaux",
            "nb.palette.create": "Créer la page « {title} »", "nb.palette.create_meta": "Nouvelle page du wiki",

            "nb.graph.lead": "Les pages devant, leurs sections dessous, tags et médias au fond. Cliquez sur un nœud pour voir ses liens.", "nb.graph.aria": "Graphe des liens du wiki", "nb.graph.hint": "Cliquez ou tabulez sur un nœud pour le sélectionner, double clic ou Entrée pour l'ouvrir.",
            "nb.graph.local": "Isoler les voisins", "nb.graph.show_all": "Graphe entier", "nb.graph.relayout": "Réorganiser",
            "nb.graph.mode": "Vue", "nb.graph.mode.layers": "Couches (3D)", "nb.graph.mode.flat": "À plat (2D)", "nb.graph.layers": "Couches visibles", "nb.graph.layer": "Couche",
            "nb.graph.layer.0": "Pages", "nb.graph.layer.1": "Sections", "nb.graph.layer.2": "Tags et médias",
            "nb.graph.turn_left": "Tourner à gauche", "nb.graph.turn_right": "Tourner à droite", "nb.graph.tilt_up": "Incliner plus", "nb.graph.tilt_down": "Incliner moins",
            "nb.graph.legend": "Types de nœuds affichés", "nb.graph.legend.page": "Page", "nb.graph.legend.orphan": "Page orpheline", "nb.graph.legend.missing": "Page manquante", "nb.graph.legend.section": "Section", "nb.graph.legend.tag": "Tag", "nb.graph.legend.media": "Média",
            "nb.graph.gesture": "Glisser pour tourner (Maj + glisser pour déplacer la vue), glisser un nœud pour le déplacer, molette pour zoomer. Sur un nœud : flèches pour passer à un autre, Ctrl + flèches pour le déplacer, Entrée l'ouvre, + et - zooment, 0 recadre, q e w s tournent et inclinent.",
            "nb.graph.selection": "Sélection", "nb.graph.kind": "Type", "nb.graph.pick": "Rien de sélectionné", "nb.graph.links_k": "Liens", "nb.graph.count": "{n} nœuds, {e} liens",

            "nb.tpl.lead": "Démarrez une page depuis un modèle : les variables sont remplies pour vous.", "nb.tpl.use": "Utiliser le modèle « {name} »", "nb.tpl.use_btn": "Utiliser", "nb.tpl.page_title": "Titre de la nouvelle page",
            "nb.tpl.untitled": "Sans titre", "nb.tpl.sample_title": "Nouvelle page",

            "nb.task.lead": "Des tâches avec une échéance et une priorité.", "nb.task.new_placeholder": "Nouvelle tâche...", "nb.task.added": "Tâche ajoutée", "nb.task.search": "Chercher dans les tâches", "nb.task.filter": "Filtre",
            "nb.task.sort": "Trier par", "nb.task.sort_due": "Échéance", "nb.task.sort_priority": "Priorité", "nb.task.sort_title": "Titre",
            "nb.task.filter.open": "Ouvertes", "nb.task.filter.today": "Aujourd'hui", "nb.task.filter.overdue": "En retard", "nb.task.filter.week": "Cette semaine", "nb.task.filter.done": "Faites", "nb.task.filter.all": "Toutes",
            "nb.task.state.overdue": "En retard", "nb.task.state.today": "Aujourd'hui", "nb.task.state.week": "Cette semaine", "nb.task.state.later": "Plus tard", "nb.task.state.someday": "Sans date", "nb.task.state.done": "Faites",
            "nb.task.priority": "Priorité", "nb.task.priority.1": "Haute", "nb.task.priority.2": "Normale", "nb.task.priority.3": "Basse",
            "nb.task.due": "Échéance", "nb.task.no_due": "Sans échéance", "nb.task.due_today": "aujourd'hui", "nb.task.due_tomorrow": "demain", "nb.task.late_days": "{n} jours de retard", "nb.task.empty": "Aucune tâche ici.",

            "nb.media.lead": "Images, GIF, vidéos, audio, PDF et modèles 3D, chacun avec sa visionneuse.", "nb.media.import": "Importer", "nb.media.filter": "Type de média", "nb.media.search": "Chercher dans les médias",
            "nb.media.none": "Aucun média ne correspond.", "nb.media.note": "Les fichiers sont des images dessinées : xnote stockerait les vrais fichiers chiffrés et les enverrait à ces visionneuses.",

            "nb.bm.lead": "Des liens enregistrés avec une vue lecture nettoyée et une copie archivée.", "nb.bm.add": "Ajouter un favori", "nb.bm.open_original": "Ouvrir l'original", "nb.bm.open_blocked": "Lien externe non ouvert dans le POC",
            "nb.bm.tab_reader": "Lecture", "nb.bm.tab_details": "Détails", "nb.bm.url": "Adresse", "nb.bm.site": "Site", "nb.bm.saved": "Enregistré", "nb.bm.archive": "Archive", "nb.bm.archived": "Page archivée",
            "nb.bm.archived_on": "Archivée le {date}", "nb.bm.not_archived": "Non archivée", "nb.bm.fingerprint": "Empreinte", "nb.bm.blocked": "Traqueurs et scripts retirés", "nb.bm.blocked_n": "{n} bloqués",
            "nb.bm.proxy": "Proxy", "nb.bm.proxy_none": "Aucun (connexion directe)", "nb.bm.sensitive_off": "Mode sensible : l'aperçu de la page n'est pas chargé automatiquement.", "nb.bm.load_anyway": "Charger l'aperçu",

            "nb.snip.lead": "Des extraits de code avec coloration syntaxique et bouton de copie.", "nb.snip.new": "Nouvel extrait", "nb.snip.search": "Chercher dans les extraits", "nb.snip.title": "Titre", "nb.snip.lang": "Langage",
            "nb.snip.code": "Code", "nb.snip.untitled": "Extrait sans titre", "nb.snip.lines": "{n} lignes",

            "nb.table.rows": "{n} lignes",

            "nb.nav.web_short": "Recherche web",

            "nb.tpl.search": "Rechercher un modèle", "nb.tpl.count": "{n} modèle(s)", "nb.tpl.help": "Vous pourrez renommer la page ensuite.",
            "nb.task.new": "Nouvelle tâche", "nb.task.count": "{n} tâche(s)", "nb.task.col_done": "Fait",
            "nb.task.col_title": "Tâche", "nb.task.empty_text": "Rien ne correspond à ces filtres.", "nb.task.show_all": "Afficher toutes les tâches",
            "nb.task.delete_title": "Supprimer « {title} » ?", "nb.task.delete_text": "La tâche est retirée de toutes les listes et du calendrier.", "nb.task.deleted": "Tâche supprimée",

            "nb.media.count": "{n} fichier(s)",
            "nb.media.none_text": "Changez le filtre de type ou importez un fichier.", "nb.bm.search": "Rechercher un marque-page", "nb.bm.count": "{n} marque-page(s)",
            "nb.bm.archived_short": "Archivé", "nb.bm.archive_now": "Archiver maintenant", "nb.bm.none": "Aucun marque-page",
            "nb.bm.none_text": "Enregistrez un lien pour le lire plus tard, même hors ligne.", "nb.bm.delete_hint": "Supprimer un marque-page supprime aussi son archive.", "nb.bm.delete_title": "Supprimer « {title} » ?",
            "nb.bm.delete_text": "Le marque-page et sa copie archivée sont supprimés.", "nb.bm.deleted": "Marque-page supprimé", "nb.snip.count": "{n} extrait(s)",
            "nb.snip.none": "Aucun extrait", "nb.snip.none_text": "Gardez les commandes et le code que vous réutilisez, avec un bouton de copie.", "nb.snip.lines_k": "Longueur",
            "nb.snip.delete_hint": "Un extrait supprimé ne peut pas être récupéré.", "nb.snip.delete_title": "Supprimer « {title} » ?", "nb.snip.delete_text": "L'extrait est supprimé.",
            "nb.snip.deleted": "Extrait supprimé",

            "search.scope_tag": "Portée {prefix}", "search.tip_tag": "# filtre par tag.", "search.tip_scope": "{prefix} + texte cherche sur le web (envoyé avec Entrée seulement).", "search.none_title": "Aucun résultat",
        },
    });
})();
