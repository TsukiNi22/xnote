/* xnote - Notebook templates on the server (docs/dev/api/M4-4A.md, "Template use"): POST /b/{b}/templates/{id}/use creates the page or the journal entry, the
   server replaces the variables ({{title}} {{date}} {{time}} {{week}} {{author}}) and writes the record. Namespace: XN.notebook.useTemplate. DOM-free.
     nb.useTemplate(id, {into, title, date, time, lang, data, dryRun, append}) -> Promise<{kind, record}>
       into "pages" | "journal"; append: the revision of an existing journal entry to add the body to (else a 409 storage.conflict with info.rev) */
(function () {
    "use strict";

    const XN = window.XN;
    const nb = XN.notebook;

    nb.baseId = function () { return (XN.store.data("notebook").base || {}).id || "notebook"; };
    /* the history of a record (docs/dev/api/M4-4D.md): the drawer of the versions, with the revert; ctx.refresh when a version came back */
    nb.openHistory = function (kind, id, title, ctx) {
        XN.ui.historyDrawer({ base: nb.baseId(), kind: kind, id: id, title: title, onChanged: function () { if (ctx && ctx.refresh) { ctx.refresh(); } } });
    };
    nb.templateKinds = function (tpl) { return tpl && Array.isArray(tpl.kinds) && tpl.kinds.length ? tpl.kinds : ["pages"]; };
    /* the body of a template in a language (a universal string or {"en": ..., "fr": ...}) */
    nb.templateBody = function (tpl) { return XN.i18n.pick(tpl.body); };

    nb.useTemplate = function (id, opts) {
        opts = opts || {};
        const base = (XN.store.data("notebook").base || {}).id || "notebook";
        const body = { author: XN.author.get(), lang: opts.lang || XN.content.defaultLang(), date: opts.date || XN.util.today() };
        ["into", "title", "time", "id", "data"].forEach(function (k) { if (opts[k] !== undefined) { body[k] = opts[k]; } });
        if (opts.dryRun) { body.dryRun = true; }
        const path = "/b/" + encodeURIComponent(base) + "/templates/" + encodeURIComponent(id) + "/use";
        const request = opts.append !== undefined ? XN.api.request("POST", path, { body: body, rev: opts.append }) : XN.api.post(path, body);
        return request.then(function (res) {
            if (opts.dryRun) { return { kind: res.data.kind, record: res.data }; }
            const kind = body.into || "pages";
            XN.store.adopt(kind, res.data);
            return { kind: kind, record: res.data };
        });
    };
})();
