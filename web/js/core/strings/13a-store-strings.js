/* xnote - strings of XN.store (loading, refused changes). EN + FR, both complete. */
(function () {
    "use strict";

    const XN = window.XN;
    XN.i18n.register({
        en: {
            "store.loading": "Loading the base...", "store.retry": "Retry", "store.load_error": "The base could not be loaded: {message}",
            "store.err.conflict": "This record was changed elsewhere: your edit was not saved, the current version is loaded.",
            "store.err.failed": "The change was not saved: {message}",
            "store.pending": "Not saved yet: {count} change(s) waiting for the server, sent again automatically. Keep this page open.",
            "store.offline": "Connection lost: reconnecting...", "store.retry_now": "Retry now", "store.sent": "The waiting changes are saved.",
            "store.lost.title": "This change was not saved", "store.lost.text": "It did not reach the base. Here is the text it carried: copy it before closing.", "store.lost.what": "the text",
            "store.err.timeout": "The server did not answer in time", "store.err.too_large": "Too large to be saved in one piece",
        },
        fr: {
            "store.loading": "Chargement de la base...", "store.retry": "Réessayer", "store.load_error": "La base n'a pas pu être chargée : {message}",
            "store.err.conflict": "Cette fiche a été modifiée ailleurs : votre modification n'est pas enregistrée, la version actuelle est chargée.",
            "store.err.failed": "La modification n'a pas été enregistrée : {message}",
            "store.pending": "Pas encore enregistré : {count} modification(s) en attente du serveur, renvoyées automatiquement. Gardez cette page ouverte.",
            "store.offline": "Connexion perdue : reconnexion...", "store.retry_now": "Réessayer maintenant", "store.sent": "Les modifications en attente sont enregistrées.",
            "store.lost.title": "Cette modification n'a pas été enregistrée", "store.lost.text": "Elle n'a pas atteint la base. Voici le texte envoyé : copiez-le avant de fermer.", "store.lost.what": "le texte",
            "store.err.timeout": "Le serveur n'a pas répondu à temps", "store.err.too_large": "Trop volumineux pour être enregistré d'un seul tenant",
        },
    });
})();
