/* xnote - strings of the history, the trash and the purge. EN + FR, both complete. */
(function () {
    "use strict";

    const XN = window.XN;
    XN.i18n.register({
        en: {
            "hist.button": "History", "hist.title": "History of {name}", "hist.loading": "Loading...", "hist.pick": "Pick a version on the left.", "hist.more": "Older versions", "hist.version": "Version", "hist.changes": "Changes since the current version",
            "hist.view": "What to show", "hist.deleted_snapshot": "(empty)", "hist.delete_note": "This version is the deletion. Restore the record from the trash of the base settings, or pick an older version.",
            "hist.unknown_author": "unknown", "hist.ai": "AI", "hist.op.create": "Created", "hist.op.update": "Edited", "hist.op.delete": "Deleted", "hist.op.revert": "Restored",
            "hist.restore": "Restore version {rev}", "hist.confirm_title": "Restore version {rev}?", "hist.confirm_text": "The record gets the content of this version as a new version: nothing of the history is lost.", "hist.restored": "Version restored",
            "hist.err": "The history refused: {message}", "hist.err_title": "The history cannot be read", "hist.restore_record": "Restore",
            "hist.trash": "Deleted records", "hist.trash_note": "Deleted records stay here until a purge removes them. Restoring brings the last version back.", "hist.trash_empty": "Nothing deleted.",
            "hist.purge": "Purge old versions", "hist.purge_note": "Old versions are deleted for good, then the file is compacted. The latest version of every record, and what is needed to restore a deleted one, stays.",
            "hist.purge_by": "Which versions", "hist.purge_keep": "Keep the newest N versions of each record", "hist.purge_before": "Delete the versions before a day", "hist.purge_trash": "Also erase the deleted records",
            "hist.purge_backup": "Also remove the copy made before the last migration", "hist.purge_go": "Purge...", "hist.purge_nothing": "Nothing to purge with these settings.", "hist.purge_progress": "Purge progress",
            "hist.purge_confirm_title": "Purge old versions?", "hist.purge_confirm_text": "{revisions} versions and {records} records will be deleted for good. The file is {size} now.",
            "hist.purge_stage.revisions": "Deleting old versions...", "hist.purge_stage.trash": "Erasing the deleted records...", "hist.purge_stage.blobs": "Removing unused files...", "hist.purge_stage.vacuum": "Compacting the file...", "hist.purge_stage.save": "Saving...",
            "hist.purge_done": "Purged: {revisions} versions, {records} records. The file went from {before} to {after}.", "hist.purge_backup_left": "A copy made before the last migration is still there.", "hist.purge_failed": "The purge failed: {message}",
        },
        fr: {
            "hist.button": "Historique", "hist.title": "Historique de {name}", "hist.loading": "Chargement...", "hist.pick": "Choisissez une version à gauche.", "hist.more": "Versions plus anciennes", "hist.version": "Version", "hist.changes": "Changements depuis la version actuelle",
            "hist.view": "Quoi afficher", "hist.deleted_snapshot": "(vide)", "hist.delete_note": "Cette version est la suppression. Restaurez la fiche depuis la corbeille des réglages de la base, ou choisissez une version plus ancienne.",
            "hist.unknown_author": "inconnu", "hist.ai": "IA", "hist.op.create": "Créée", "hist.op.update": "Modifiée", "hist.op.delete": "Supprimée", "hist.op.revert": "Restaurée",
            "hist.restore": "Restaurer la version {rev}", "hist.confirm_title": "Restaurer la version {rev} ?", "hist.confirm_text": "La fiche reprend le contenu de cette version comme une nouvelle version : rien de l'historique n'est perdu.", "hist.restored": "Version restaurée",
            "hist.err": "L'historique a refusé : {message}", "hist.err_title": "L'historique est illisible", "hist.restore_record": "Restaurer",
            "hist.trash": "Fiches supprimées", "hist.trash_note": "Les fiches supprimées restent ici jusqu'à ce qu'une purge les retire. Restaurer ramène la dernière version.", "hist.trash_empty": "Rien de supprimé.",
            "hist.purge": "Purger les anciennes versions", "hist.purge_note": "Les anciennes versions sont supprimées pour de bon, puis le fichier est compacté. La dernière version de chaque fiche, et ce qu'il faut pour restaurer une fiche supprimée, restent.",
            "hist.purge_by": "Quelles versions", "hist.purge_keep": "Garder les N dernières versions de chaque fiche", "hist.purge_before": "Supprimer les versions avant un jour", "hist.purge_trash": "Effacer aussi les fiches supprimées",
            "hist.purge_backup": "Retirer aussi la copie faite avant la dernière migration", "hist.purge_go": "Purger...", "hist.purge_nothing": "Rien à purger avec ces réglages.", "hist.purge_progress": "Progression de la purge",
            "hist.purge_confirm_title": "Purger les anciennes versions ?", "hist.purge_confirm_text": "{revisions} versions et {records} fiches seront supprimées pour de bon. Le fichier fait {size} actuellement.",
            "hist.purge_stage.revisions": "Suppression des anciennes versions...", "hist.purge_stage.trash": "Effacement des fiches supprimées...", "hist.purge_stage.blobs": "Retrait des fichiers inutilisés...", "hist.purge_stage.vacuum": "Compactage du fichier...", "hist.purge_stage.save": "Enregistrement...",
            "hist.purge_done": "Purge faite : {revisions} versions, {records} fiches. Le fichier est passé de {before} à {after}.", "hist.purge_backup_left": "Une copie faite avant la dernière migration est toujours là.", "hist.purge_failed": "La purge a échoué : {message}",
        },
    });
})();
