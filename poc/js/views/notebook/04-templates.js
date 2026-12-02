/* xnote POC - Notebook > Templates: gallery of page templates; "Use" creates a page in memory and opens its editor.
   View id: notebook.templates */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;

    function preview(tpl) {
        const box = h("div");
        XN.md.mount(box, tpl.body.replace(/\{\{title\}\}/g, XN.t("nb.tpl.sample_title")).replace(/\{\{date\}\}/g, XN.util.today()), {});
        return box;
    }
    function useTemplate(ctx, tpl) {
        const input = h("input", { type: "text", placeholder: XN.t("nb.tpl.page_title"), "aria-label": XN.t("nb.tpl.page_title"), style: { width: "100%" } });
        XN.ui.modal({
            title: XN.t("nb.tpl.use", { name: XN.i18n.pick(tpl.name) }), width: 460, body: XN.ui.field(XN.t("nb.tpl.page_title"), input),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("ui.create"), primary: true, onClick: function () {
                const title = input.value.trim() || XN.t("nb.tpl.untitled");
                const page = nb.createPage(title, tpl.id);
                XN.router.go(XN.router.href("notebook.wiki", page.id, "edit"));
            } }],
        });
    }

    XN.views.register("notebook.templates", {
        titleKey: "nb.nav.templates", icon: "template", section: "main", order: 30,
        render: function (ctx) {
            return h("div", XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.templates"), lead: XN.t("nb.tpl.lead") }),
                h("div.grid", { style: { "--min": "260px" } }, ctx.data.templates.map(function (tpl) {
                    return h("div.tile", { style: { cursor: "default" } },
                        h("div.cluster", XN.icon(tpl.icon), h("span.title", XN.i18n.pick(tpl.name))),
                        h("p.muted.small", { style: { margin: 0 } }, XN.i18n.pick(tpl.desc)),
                        h("div.card", { style: { padding: "10px 12px", maxHeight: "170px", overflow: "hidden", marginBottom: 0, fontSize: "var(--fs-s)" } }, preview(tpl)),
                        h("button.btn.primary", { type: "button", onclick: function () { useTemplate(ctx, tpl); } }, XN.icon("plus"), XN.t("nb.tpl.use_btn")));
                })));
        },
    });
})();
