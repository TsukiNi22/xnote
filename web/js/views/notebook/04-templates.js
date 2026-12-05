/* xnote POC - Notebook > Templates: gallery of page templates; "Use" creates a page in memory and opens its editor.
   View id: notebook.templates */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;

    function preview(tpl) {
        const box = h("div.nb-article.nb-tpl-preview");
        XN.md.mount(box, nb.templateBody(tpl).replace(/\{\{\s*title\s*\}\}/g, t("nb.tpl.sample_title")).replace(/\{\{\s*date\s*\}\}/g, XN.util.today()).replace(/\{\{\s*week\s*\}\}/g, "").replace(/\{\{\s*(time|author)\s*\}\}/g, ""), {});
        return box;
    }
    /* the server makes the record: a page, or the journal entry of a day (appended to when it exists) */
    function useTemplate(tpl) {
        const kinds = nb.templateKinds(tpl);
        const into = h("select", { "aria-label": t("nb.tpl.into") }, kinds.map(function (k) { return h("option", { value: k }, t("nb.tpl.into." + k)); }));
        const input = h("input", { type: "text", placeholder: t("nb.tpl.page_title"), "aria-label": t("nb.tpl.page_title") });
        const day = h("input", { type: "date", value: XN.util.today(), "aria-label": t("nb.tpl.date") });
        const titleField = ui.field(t("nb.tpl.page_title"), input, { help: t("nb.tpl.help"), required: true });
        const dayField = ui.field(t("nb.tpl.date"), day);
        const intoField = kinds.length > 1 ? ui.field(t("nb.tpl.into"), into) : null;
        const sync = function () { titleField.hidden = into.value === "journal"; dayField.hidden = into.value !== "journal"; };
        into.addEventListener("change", sync);
        sync();
        const done = function (made) {
            if (made.kind === "journal") { XN.router.go(XN.router.href("notebook.journal", made.record.id)); } else { XN.router.go(XN.router.href("notebook.wiki", made.record.id, "edit")); }
        };
        const run = function (opts) {
            return nb.useTemplate(tpl.id, opts).then(done, function (err) {
                if (err.code === "storage.conflict" && opts.into === "journal" && err.info && err.info.rev !== undefined) {
                    ui.confirm(t("nb.tpl.append_title"), t("nb.tpl.append_text", { date: opts.date }), function () { run(Object.assign({}, opts, { append: err.info.rev })); });
                    return;
                }
                ui.toast(t("nb.tpl.err", { message: err.message }));
            });
        };
        ui.modal({ title: t("nb.tpl.use", { name: XN.i18n.pick(tpl.name) }), width: 460, body: h("div.stack", intoField, titleField, dayField),
            actions: [{ label: t("ui.cancel") }, { label: t("ui.create"), primary: true, onClick: function () {
                if (into.value === "journal") { run({ into: "journal", date: day.value || XN.util.today() }); return; }
                run({ into: "pages", title: input.value.trim() || t("nb.tpl.untitled") });
            } }] });
    }

    XN.views.register("notebook.templates", {
        titleKey: "nb.nav.templates", icon: "template", section: "main", order: 30,
        render: function (ctx) {
            const st = ctx.local;
            const out = h("div");
            const bar = ui.toolbar({ search: { value: st.q || "", placeholder: t("nb.tpl.search"), onInput: function (v) { st.q = v; fill(); }, items: function () { return ctx.data.templates.map(function (tpl) { return { label: XN.i18n.pick(tpl.name), sub: XN.i18n.pick(tpl.desc), icon: tpl.icon }; }); } }, count: "" });
            function fill() {
                const q = String(st.q || "").trim();
                const list = !q ? ctx.data.templates : XN.search.filter(ctx.data.templates, q, { fields: [
                    { key: "name", get: function (tpl) { return XN.i18n.pick(tpl.name); } },
                    { key: "desc", weight: 0.8, get: function (tpl) { return XN.i18n.pick(tpl.desc); } }] });
                XN.clear(out);
                bar.setCount(t("nb.tpl.count", { n: list.length }));
                if (!list.length) { out.appendChild(ui.state({ kind: "noresults", query: st.q, onClear: function () { st.q = ""; ctx.refresh(); } })); return; }
                out.appendChild(h("div.grid.nb-tpl-grid", { style: { "--min": "280px" } }, list.map(function (tpl) {
                    const name = XN.i18n.pick(tpl.name);
                    const card = ui.panel({ title: name, icon: tpl.icon, actions: [{ label: t("nb.tpl.use_btn"), icon: "plus", primary: true, sm: true, onClick: function () { useTemplate(tpl); } }] },
                        h("p.muted.small.nb-tpl-desc", nb.kit.mark(XN.i18n.pick(tpl.desc), q)), preview(tpl));
                    const head = card.querySelector(".panel-head h2");
                    if (head && q) { XN.clear(head); [].concat(nb.kit.mark(name, q)).forEach(function (n) { head.appendChild(typeof n === "string" ? document.createTextNode(n) : n); }); }
                    return card;
                })));
            }
            fill();
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.templates"), lead: t("nb.tpl.lead") }, bar, out);
        },
    });
})();
