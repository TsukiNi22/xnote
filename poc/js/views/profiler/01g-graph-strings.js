/* xnote POC - Profiler strings of the layered graph and of the shared graph renderer. */
(function () {
    "use strict";

    window.XN.i18n.register({
        en: {
            "gv.model_aria": "Simulated 3D model: left and right turn it, Space spins it",
            "gv.view": "View", "gv.mode.layers": "3D", "gv.mode.flat": "2D", "gv.toolbar": "Graph tools", "gv.options": "Display options",
            "gv.turn_left": "Turn left", "gv.turn_right": "Turn right", "gv.tilt_up": "Tilt up", "gv.tilt_down": "Tilt down",
            "gv.fit": "Fit", "gv.fit_key": "Fit the graph (0)", "gv.reset": "Reset view", "gv.reset_key": "Start position, zoom and angle (R)",
            "gv.rearrange": "Re-arrange", "gv.more": "More", "gv.freeze": "Freeze", "gv.resume": "Resume", "gv.fullscreen": "Fullscreen", "gv.exit_full": "Leave fullscreen (Esc)",
            "gv.axes": "Axes: click for the start angle, double click for the start view",
            "gv.layers": "Layers", "gv.display": "Display", "gv.search": "Search a node", "gv.names": "Show names", "gv.isolate": "Isolate the selection",
            "gv.categories": "Categories", "gv.cats_only": "Categories only", "gv.cats_hint": "Open or close this category",
            "gv.forces": "Forces", "gv.forces_on": "Live layout", "gv.strength": "Strength", "gv.distance": "Link distance", "gv.cluster": "Gather each category",
            "gv.filters": "Filters",
            "pr.graph.layer": "Layer", "pr.graph.layer.0": "People and organizations", "pr.graph.layer.1": "Accounts, places, identifiers", "pr.graph.layer.2": "Media and sources",
            "pr.graph.media": "Media", "pr.graph.sources": "Sources", "pr.graph.source": "Source", "pr.graph.has_model": "has a 3D model",
            "pr.graph.spin": "Spin", "pr.graph.model_sim": "Simulated preview",
        },
        fr: {
            "gv.model_aria": "Modèle 3D simulé : gauche et droite le tournent, Espace le fait tourner",
            "gv.view": "Vue", "gv.mode.layers": "3D", "gv.mode.flat": "2D", "gv.toolbar": "Outils du graphe", "gv.options": "Options d'affichage",
            "gv.turn_left": "Tourner à gauche", "gv.turn_right": "Tourner à droite", "gv.tilt_up": "Incliner vers le haut", "gv.tilt_down": "Incliner vers le bas",
            "gv.fit": "Cadrer", "gv.fit_key": "Cadrer le graphe (0)", "gv.reset": "Vue de départ", "gv.reset_key": "Position, zoom et angle de départ (R)",
            "gv.rearrange": "Replacer", "gv.more": "Plus", "gv.freeze": "Figer", "gv.resume": "Reprendre", "gv.fullscreen": "Plein écran", "gv.exit_full": "Quitter le plein écran (Échap)",
            "gv.axes": "Axes : clic pour l'angle de départ, double clic pour la vue de départ",
            "gv.layers": "Couches", "gv.display": "Affichage", "gv.search": "Chercher un nœud", "gv.names": "Afficher les noms", "gv.isolate": "Isoler la sélection",
            "gv.categories": "Catégories", "gv.cats_only": "Catégories seulement", "gv.cats_hint": "Ouvrir ou fermer cette catégorie",
            "gv.forces": "Forces", "gv.forces_on": "Disposition animée", "gv.strength": "Force", "gv.distance": "Longueur des liens", "gv.cluster": "Regrouper chaque catégorie",
            "gv.filters": "Filtres",
            "pr.graph.layer": "Couche", "pr.graph.layer.0": "Personnes et organisations", "pr.graph.layer.1": "Comptes, lieux, identifiants", "pr.graph.layer.2": "Médias et sources",
            "pr.graph.media": "Médias", "pr.graph.sources": "Sources", "pr.graph.source": "Source", "pr.graph.has_model": "a un modèle 3D",
            "pr.graph.spin": "Faire tourner", "pr.graph.model_sim": "Aperçu simulé",
        },
    });
})();
