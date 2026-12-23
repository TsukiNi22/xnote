/* xnote - strings of XN.store (loading, refused changes). EN + FR, both complete. */
(function () {
    "use strict";

    const XN = window.XN;
    XN.i18n.register({
        en: {
            "store.loading": "Loading the base...", "store.retry": "Retry", "store.load_error": "The base could not be loaded: {message}",
            "store.err.conflict": "This record was changed elsewhere: your edit was not saved, the current version is shown.",
            "store.err.failed": "The change was not saved: {message}",
        },
        fr: {
            "store.loading": "Chargement de la base...", "store.retry": "Réessayer", "store.load_error": "La base n'a pas pu être chargée : {message}",
            "store.err.conflict": "Cette fiche a été modifiée ailleurs : votre modification n'est pas enregistrée, la version actuelle est affichée.",
            "store.err.failed": "La modification n'a pas été enregistrée : {message}",
        },
    });
})();
