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
        XN.md.mount(box, tpl.body.replace(/\{\{title\}\}/g, t("nb.tpl.sample_title")).replace(/\{\{date\}\}/g, XN.util.today()), {});
        return box;
    }
    function useTemplate(tpl) {
        const input = h("input", { type: "text", placeholder: t("nb.tpl.page_title"), "aria-label": t("nb.tpl.page_title") });
        ui.modal({ title: t("nb.tpl.use", { name: XN.i18n.pick(tpl.name) }), width: 460, body: ui.field(t("nb.tpl.page_title"), input, { help: t("nb.tpl.help"), required: true }),
            actions: [{ label: t("ui.cancel") }, { label: t("ui.create"), primary: true, onClick: function () {
                const page = nb.createPage(input.value.trim() || t("nb.tpl.untitled"), tpl.id);
                XN.router.go(XN.router.href("notebook.wiki", page.id, "edit"));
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
