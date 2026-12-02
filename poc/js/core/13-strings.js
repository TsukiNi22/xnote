/* xnote POC - core strings (shell, POC toolbar, palette, viewers, levels, modes). EN + FR, both complete.
   Convention: a mode / screen file adds its own strings with XN.i18n.register in its own strings file. */
(function () {
    "use strict";

    const XN = window.XN;
    XN.i18n.register({
        en: {
            "ui.close": "Close", "ui.cancel": "Cancel", "ui.confirm": "Confirm", "ui.menu": "Open the menu", "ui.navigation": "Navigation",
            "ui.save": "Save", "ui.delete": "Delete", "ui.edit": "Edit", "ui.add": "Add", "ui.create": "Create", "ui.open": "Open", "ui.back": "Back",
            "ui.search": "Search", "ui.all": "All", "ui.none": "None", "ui.copy": "Copy", "ui.copied": "Copied", "ui.reset": "Reset", "ui.today": "Today",
            "ui.simulated": "Simulated in the POC", "ui.view_error": "This view failed: {view}",
            "ui.external_blocked": "External link not opened in the POC: {url}",
            "ui.breadcrumb": "Breadcrumb", "ui.side_collapse": "Collapse the menu", "ui.side_expand": "Expand the menu",
            "ui.loading": "Loading...", "ui.error": "Something went wrong", "ui.retry": "Try again", "ui.copy_value": "Copy {what}", "ui.copied_what": "{what} copied",
            "ui.search_clear": "Clear the search", "ui.sort_by": "Sort by {col}", "ui.sort_asc": "ascending", "ui.sort_desc": "descending", "ui.results": "{n} results",
            "ui.of_total": "{n} of {total}", "ui.selected_n": "{n} selected", "ui.required": "required", "ui.danger_zone": "Danger zone", "ui.more": "More actions",
            "ui.view_list": "List", "ui.view_grid": "Grid", "ui.filters": "Filters", "ui.recent": "Recent", "ui.quick_actions": "Quick actions", "ui.activity": "Activity", "ui.alerts": "To look at",
            "ui.no_results": "No result", "ui.no_results_text": "Nothing matches the search or the filters.", "ui.nothing_yet": "Nothing here yet",
            "poc.title": "POC demo switches", "poc.toggle": "Show / hide the POC toolbar", "poc.theme": "Theme", "poc.lang": "Language", "poc.mode": "Mode", "poc.level": "Level",
            "poc.styles": "Styles", "poc.styles_title": "Open the styles page (all the GUI and TTY styles side by side)",
            "mode.profiler": "Profiler", "mode.notebook": "Notebook", "mode.vault": "Vault",
            "mode.desc.profiler": "Entities, relations, timeline and sources of an investigation",
            "mode.desc.notebook": "Markdown wiki, journal, tasks, media, bookmarks, snippets and tables",
            "mode.desc.vault": "Accounts, TOTP codes, API keys, documents and secrets",
            "level.open": "Open", "level.restricted": "Restricted", "level.custom": "Custom",
            "level.desc.open": "Not encrypted, not sensitive", "level.desc.restricted": "Encrypted and sensitive (no trace)", "level.desc.custom": "You choose: encrypted and / or sensitive",
            "level.not_allowed": "Not possible in {mode} mode", "level.encrypted": "encrypted", "level.sensitive": "sensitive", "level.sensitive_badge": "RAM only",
            "section.main": "Main", "section.app": "Application", "section.library": "Library", "section.organize": "Organize", "section.tools": "Tools", "section.data": "Data",
            "section.entities": "Entities", "section.analysis": "Analysis", "section.secrets": "Secrets",
            "coming.title": "Coming in the next sessions of the POC", "coming.text": "The screen \"{view}\" is not built yet. It plugs into the app shell by registering a view.", "coming.sidebar": "No view yet for this mode.",
            "status.index": "index: {docs} docs / {terms} terms", "status.encrypted": "encrypted", "status.clear": "not encrypted", "status.ram_only": "RAM only", "status.disk": "disk", "status.demo_date": "demo date {date}",
            "search.title": "Search", "search.open": "Open the search", "search.placeholder": "Search in {base}…", "search.short": "Search…", "search.go_to": "Go to",
            "search.hint.move": "move", "search.hint.open": "open", "search.hint.facet": "section", "search.hint.complete": "complete", "search.hint.close": "close",
            "search.stats": "{docs} documents, {terms} terms", "search.facet.all": "All", "search.facet.tag": "Filter by this tag",
            "search.did_you_mean": "Did you mean", "search.partial": "No item has all the words: showing items with some of them.", "search.recent": "Recent items and actions", "search.recent_group": "Recent",
            "search.none": "Nothing found. Try fewer words, or a different spelling.", "search.classify": "This text looks like \"{section}\" ({pct} %).", "search.related": "Related",
            "search.section.actions": "Actions", "search.field.body": "Content", "search.field.keywords": "Keywords", "search.field.subtitle": "Subtitle", "search.field.heading": "Headings", "search.field.alias": "Aliases",
            "viewer.play": "Play", "viewer.pause": "Pause", "viewer.seek": "Position", "viewer.speed": "Speed", "viewer.fit": "Fit", "viewer.zoom_in": "Zoom in", "viewer.zoom_out": "Zoom out",
            "viewer.prev": "Previous page", "viewer.next": "Next page", "viewer.page": "Page {n} / {total}", "viewer.loop_note": "Looping animation", "viewer.autorotate": "Auto-rotate",
            "viewer.drag_rotate": "Drag to rotate", "viewer.vertices": "vertices",
            "media.type.image": "Image", "media.type.gif": "GIF", "media.type.video": "Video", "media.type.audio": "Audio", "media.type.pdf": "PDF", "media.type.3d": "3D model",
            "reader.cleaned": "Cleaned reader view: {n} trackers and scripts removed", "reader.archive": "Archive", "reader.sensitive_off": "Preview is off by default on a sensitive base: the site would see your IP address. This reader view is a simulation.",
        },
        fr: {
            "ui.close": "Fermer", "ui.cancel": "Annuler", "ui.confirm": "Confirmer", "ui.menu": "Ouvrir le menu", "ui.navigation": "Navigation",
            "ui.save": "Enregistrer", "ui.delete": "Supprimer", "ui.edit": "Modifier", "ui.add": "Ajouter", "ui.create": "Créer", "ui.open": "Ouvrir", "ui.back": "Retour",
            "ui.search": "Rechercher", "ui.all": "Tout", "ui.none": "Aucun", "ui.copy": "Copier", "ui.copied": "Copié", "ui.reset": "Réinitialiser", "ui.today": "Aujourd'hui",
            "ui.simulated": "Simulé dans le POC", "ui.view_error": "Cette vue a échoué : {view}",
            "ui.external_blocked": "Lien externe non ouvert dans le POC : {url}",
            "ui.breadcrumb": "Fil d'Ariane", "ui.side_collapse": "Replier le menu", "ui.side_expand": "Déplier le menu",
            "ui.loading": "Chargement...", "ui.error": "Quelque chose s'est mal passé", "ui.retry": "Réessayer", "ui.copy_value": "Copier {what}", "ui.copied_what": "{what} copié",
            "ui.search_clear": "Effacer la recherche", "ui.sort_by": "Trier par {col}", "ui.sort_asc": "croissant", "ui.sort_desc": "décroissant", "ui.results": "{n} résultats",
            "ui.of_total": "{n} sur {total}", "ui.selected_n": "{n} sélectionnés", "ui.required": "obligatoire", "ui.danger_zone": "Zone dangereuse", "ui.more": "Autres actions",
            "ui.view_list": "Liste", "ui.view_grid": "Grille", "ui.filters": "Filtres", "ui.recent": "Récent", "ui.quick_actions": "Actions rapides", "ui.activity": "Activité", "ui.alerts": "À regarder",
            "ui.no_results": "Aucun résultat", "ui.no_results_text": "Rien ne correspond à la recherche ou aux filtres.", "ui.nothing_yet": "Rien ici pour l'instant",
            "poc.title": "Commutateurs de démo du POC", "poc.toggle": "Afficher / masquer la barre du POC", "poc.theme": "Thème", "poc.lang": "Langue", "poc.mode": "Mode", "poc.level": "Niveau",
            "poc.styles": "Styles", "poc.styles_title": "Ouvrir la page des styles (tous les styles GUI et TTY côte à côte)",
            "mode.profiler": "Profiler", "mode.notebook": "Notebook", "mode.vault": "Coffre",
            "mode.desc.profiler": "Entités, relations, chronologie et sources d'une enquête",
            "mode.desc.notebook": "Wiki Markdown, journal, tâches, médias, favoris, extraits de code et tableaux",
            "mode.desc.vault": "Comptes, codes TOTP, clés d'API, documents et secrets",
            "level.open": "Ouvert", "level.restricted": "Restreint", "level.custom": "Personnalisé",
            "level.desc.open": "Ni chiffrée, ni sensible", "level.desc.restricted": "Chiffrée et sensible (aucune trace)", "level.desc.custom": "À vous de choisir : chiffrée et / ou sensible",
            "level.not_allowed": "Impossible en mode {mode}", "level.encrypted": "chiffrée", "level.sensitive": "sensible", "level.sensitive_badge": "RAM seule",
            "section.main": "Principal", "section.app": "Application", "section.library": "Bibliothèque", "section.organize": "Organiser", "section.tools": "Outils", "section.data": "Données",
            "section.entities": "Entités", "section.analysis": "Analyse", "section.secrets": "Secrets",
            "coming.title": "À venir dans les prochaines sessions du POC", "coming.text": "L'écran « {view} » n'est pas encore construit. Il se branche sur la coque de l'application en enregistrant une vue.", "coming.sidebar": "Aucune vue pour ce mode pour l'instant.",
            "status.index": "index : {docs} docs / {terms} termes", "status.encrypted": "chiffrée", "status.clear": "non chiffrée", "status.ram_only": "RAM seule", "status.disk": "disque", "status.demo_date": "date de démo {date}",
            "search.title": "Recherche", "search.open": "Ouvrir la recherche", "search.placeholder": "Rechercher dans {base}…", "search.short": "Rechercher…", "search.go_to": "Aller à",
            "search.hint.move": "naviguer", "search.hint.open": "ouvrir", "search.hint.facet": "section", "search.hint.complete": "compléter", "search.hint.close": "fermer",
            "search.stats": "{docs} documents, {terms} termes", "search.facet.all": "Tout", "search.facet.tag": "Filtrer par ce tag",
            "search.did_you_mean": "Vouliez-vous dire", "search.partial": "Aucun élément ne contient tous les mots : affichage de ceux qui en contiennent une partie.", "search.recent": "Éléments récents et actions", "search.recent_group": "Récents",
            "search.none": "Rien trouvé. Essayez moins de mots, ou une autre orthographe.", "search.classify": "Ce texte ressemble à « {section} » ({pct} %).", "search.related": "Liés",
            "search.section.actions": "Actions", "search.field.body": "Contenu", "search.field.keywords": "Mots-clés", "search.field.subtitle": "Sous-titre", "search.field.heading": "Titres", "search.field.alias": "Alias",
            "viewer.play": "Lecture", "viewer.pause": "Pause", "viewer.seek": "Position", "viewer.speed": "Vitesse", "viewer.fit": "Ajuster", "viewer.zoom_in": "Zoom avant", "viewer.zoom_out": "Zoom arrière",
            "viewer.prev": "Page précédente", "viewer.next": "Page suivante", "viewer.page": "Page {n} / {total}", "viewer.loop_note": "Animation en boucle", "viewer.autorotate": "Rotation auto",
            "viewer.drag_rotate": "Glisser pour tourner", "viewer.vertices": "sommets",
            "media.type.image": "Image", "media.type.gif": "GIF", "media.type.video": "Vidéo", "media.type.audio": "Audio", "media.type.pdf": "PDF", "media.type.3d": "Modèle 3D",
            "reader.cleaned": "Vue lecteur nettoyée : {n} pisteurs et scripts retirés", "reader.archive": "Archiver", "reader.sensitive_off": "L'aperçu est désactivé par défaut sur une base sensible : le site verrait votre adresse IP. Cette vue lecteur est une simulation.",
        },
    });

    /* Modes of the product. levels = levels allowed for the mode (SPEC: Notebook = Open only, Vault = encrypted at least). */
    XN.modes.register({ id: "profiler", titleKey: "mode.profiler", icon: "users", defaultView: "home", levels: ["open", "restricted", "custom"], defaultLevel: "restricted" });
    XN.modes.register({ id: "notebook", titleKey: "mode.notebook", icon: "book", defaultView: "home", levels: ["open"], defaultLevel: "open" });
    XN.modes.register({ id: "vault", titleKey: "mode.vault", icon: "key", defaultView: "home", levels: ["restricted", "custom"], defaultLevel: "restricted" });
    XN.modes.register({ id: "app", titleKey: "section.app", icon: "settings", defaultView: "home", levels: ["open", "restricted", "custom"], defaultLevel: "open" });
})();
