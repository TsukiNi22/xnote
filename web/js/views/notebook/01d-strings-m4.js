/* xnote - Notebook strings of the M4 features on the real routes: media upload, content languages, history, purge, tables on the server. EN + FR, both complete. */
(function () {
    "use strict";

    const XN = window.XN;
    XN.i18n.register({
        en: {
            "nb.media.storage": "Storage used by the files of this base: {size}.", "nb.media.uploaded": "Stored", "nb.media.delete": "Delete", "nb.media.deleted": "File deleted",
            "nb.media.delete_title": "Delete \"{title}\"?", "nb.media.delete_text": "The record and its file are removed. A page that embeds it shows a broken image until you edit it.",
            "nb.media.no_viewer": "No viewer for this file here", "nb.media.no_viewer_text": "Download the file to open it with another application.", "nb.media.download": "Download",
            "nb.media.decoy_title": "A decoy base exists", "nb.media.decoy_text": "A person who opens the decoy sees that other files exist and their sizes, not their content.", "nb.media.decoy_ok": "Import anyway",
            "nb.media.err.mime": "This type of file is refused.", "nb.media.err.large": "The file is over 4 GiB.", "nb.media.err.busy": "Two imports are already running: retry in a moment.",
            "nb.media.err.space": "Not enough free space for this file.", "nb.media.err.readonly": "This base is open read-only.", "nb.media.err.failed": "The import failed: {message}",
            "nb.table.loading": "Loading the rows...", "nb.table.load_more": "Load more ({n} left)", "nb.table.err": "The table refused the change: {message}", "nb.table.err_title": "The rows cannot be read",
            "nb.table.retyped": "Column converted ({n} rows rewritten)", "nb.table.retype_title": "Change the type of \"{name}\"?",
            "nb.table.retype_text": "{n} of {rows} values do not fit the new type and will be emptied (for example: {sample}). The change is one write for the whole column.",
            "nb.tpl.into": "Create", "nb.tpl.into.pages": "A page", "nb.tpl.into.journal": "A journal entry", "nb.tpl.date": "Day", "nb.tpl.append_title": "This day already has an entry",
            "nb.tpl.append_text": "Add the template to the entry of {date}, after what is written?", "nb.tpl.err": "The template could not be used: {message}",
            "nb.graph.legend.journal": "Journal entry", "nb.graph.truncated": "The graph is cut at {n} nodes: filter the kinds or open a node to see its neighbours.",
        },
        fr: {
            "nb.media.storage": "Espace utilisé par les fichiers de cette base : {size}.", "nb.media.uploaded": "Enregistré", "nb.media.delete": "Supprimer", "nb.media.deleted": "Fichier supprimé",
            "nb.media.delete_title": "Supprimer « {title} » ?", "nb.media.delete_text": "La fiche et son fichier sont retirés. Une page qui l'intègre affiche une image cassée jusqu'à sa modification.",
            "nb.media.no_viewer": "Pas de visionneuse pour ce fichier ici", "nb.media.no_viewer_text": "Téléchargez le fichier pour l'ouvrir avec une autre application.", "nb.media.download": "Télécharger",
            "nb.media.decoy_title": "Une base leurre existe", "nb.media.decoy_text": "Une personne qui ouvre le leurre voit que d'autres fichiers existent et leur taille, pas leur contenu.", "nb.media.decoy_ok": "Importer quand même",
            "nb.media.err.mime": "Ce type de fichier est refusé.", "nb.media.err.large": "Le fichier dépasse 4 Gio.", "nb.media.err.busy": "Deux imports sont déjà en cours : réessayez dans un instant.",
            "nb.media.err.space": "Pas assez d'espace libre pour ce fichier.", "nb.media.err.readonly": "Cette base est ouverte en lecture seule.", "nb.media.err.failed": "L'import a échoué : {message}",
            "nb.table.loading": "Chargement des lignes...", "nb.table.load_more": "Charger la suite ({n} restantes)", "nb.table.err": "Le tableau a refusé la modification : {message}", "nb.table.err_title": "Les lignes sont illisibles",
            "nb.table.retyped": "Colonne convertie ({n} lignes réécrites)", "nb.table.retype_title": "Changer le type de « {name} » ?",
            "nb.table.retype_text": "{n} valeurs sur {rows} ne rentrent pas dans le nouveau type et seront vidées (par exemple : {sample}). Le changement est une seule écriture pour toute la colonne.",
            "nb.tpl.into": "Créer", "nb.tpl.into.pages": "Une page", "nb.tpl.into.journal": "Une entrée de journal", "nb.tpl.date": "Jour", "nb.tpl.append_title": "Ce jour a déjà une entrée",
            "nb.tpl.append_text": "Ajouter le modèle à l'entrée du {date}, après ce qui est écrit ?", "nb.tpl.err": "Le modèle n'a pas pu être utilisé : {message}",
            "nb.graph.legend.journal": "Entrée de journal", "nb.graph.truncated": "Le graphe est coupé à {n} nœuds : filtrez les types ou ouvrez un nœud pour voir ses voisins.",
        },
    });
})();
