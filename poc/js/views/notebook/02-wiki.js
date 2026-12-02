/* xnote POC - Notebook > Wiki: Markdown pages with [[links]], backlinks, outline, related pages, live editor.
   Routes: #/notebook/wiki (list) , /wiki/<id> (read) , /wiki/<id>/edit , /wiki/new/<title> (create from a missing link).
   View id: notebook.wiki */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;

    function mdOptions(headings) {
        return { resolveLink: nb.resolve, headings: headings, idPrefix: "wk-", media: nb.media, onMedia: XN.viewers.open };
    }

    /* left column: filter + page list grouped by folder */
    function sideList(ctx, current) {
        const st = ctx.local;
        const box = h("div.split-side");
        const filter = h("input", { type: "search", placeholder: XN.t("nb.wiki.filter"), value: st.filter || "", "aria-label": XN.t("nb.wiki.filter"), style: { width: "calc(100% - 16px)", margin: "8px" } });
        const list = h("div");
        function draw() {
            XN.clear(list);
            const key = XN.search.core.fold(st.filter || "");
            const groups = XN.util.groupBy(ctx.data.pages.filter(function (p) {
                return (!st.tag || p.tags.indexOf(st.tag) >= 0) && (!key || XN.search.core.fold(p.title).indexOf(key) >= 0);
            }), function (p) { return p.folder; });
            Object.keys(groups).sort().forEach(function (folder) {
                list.appendChild(h("div.nav-title", { style: { margin: "10px 10px 2px" } }, folder));
                groups[folder].forEach(function (p) {
                    list.appendChild(h("a.row" + (current && current.id === p.id ? ".on" : ""), { href: XN.router.href("notebook.wiki", p.id) }, XN.icon("wiki"), h("span.text", h("div.title", p.title))));
                });
            });
            if (!list.firstChild) { list.appendChild(h("p.muted.small", { style: { padding: "8px 12px" } }, XN.t("nb.wiki.none"))); }
        }
        filter.addEventListener("input", function () { st.filter = filter.value; draw(); });
        const tags = nb.tagCounts();
        box.appendChild(filter);
        box.appendChild(h("div.cluster", { style: { padding: "0 8px 4px" } }, Object.keys(tags).sort().slice(0, 10).map(function (t) {
            return h("button.chip" + (st.tag === t ? ".on" : ""), { type: "button", onclick: function () { st.tag = st.tag === t ? null : t; ctx.refresh(); } }, "#" + t);
        })));
        box.appendChild(list);
        draw();
        return box;
    }

    function panel(title, icon, children) {
        return h("div.card", h("div.card-head", XN.icon(icon), h("h3", title)), children);
    }
    function pageLink(p) {
        if (p.missing) { return h("a.row", { href: XN.router.href("notebook.wiki", "new", p.title) }, XN.icon("plus"), h("span.text", h("div.title", p.title), h("div.sub", XN.t("nb.wiki.missing")))); }
        return h("a.row", { href: XN.router.href("notebook.wiki", p.id) }, XN.icon("wiki"), h("span.text", h("div.title", p.title), h("div.sub", p.folder)));
    }

    function readPage(ctx, page) {
        const headings = [];
        const body = h("div");
        XN.md.mount(body, page.body, mdOptions(headings));
        const back = nb.backlinks(page);
        const out = nb.outgoing(page);
        const related = XN.search.engine("notebook").related("page:" + page.id, 4).filter(function (r) { return r.doc.section === "pages"; });
        const outline = h("div.stack", headings.filter(function (x) { return x.level > 1; }).map(function (x) {
            return h("button.btn.ghost.sm", { type: "button", style: { justifyContent: "flex-start", paddingLeft: (x.level - 2) * 12 + 8 + "px" }, onclick: function () { const el = document.getElementById(x.id); if (el) { el.scrollIntoView({ behavior: "smooth", block: "start" }); } } }, x.text);
        }));
        const isOrphan = nb.orphans().indexOf(page) >= 0;
        return h("div",
            h("section.card",
                h("div.card-head", h("h2", page.title), page.pinned ? XN.ui.badge(XN.t("nb.wiki.pinned"), "accent") : null, isOrphan ? XN.ui.badge(XN.t("nb.wiki.orphan"), "warn") : null,
                    h("a.btn", { href: XN.router.href("notebook.wiki", page.id, "edit") }, XN.icon("edit"), XN.t("ui.edit")),
                    h("a.btn", { href: XN.router.href("notebook.graph", page.id) }, XN.icon("graph"), XN.t("nb.wiki.in_graph"))),
                h("div.cluster.small.muted", { style: { marginBottom: "12px" } }, XN.icon("folder", 14), page.folder, "·", XN.t("nb.wiki.updated", { date: XN.i18n.date(page.updated) }),
                    page.tags.map(function (t) { return XN.ui.chip("#" + t); })),
                body),
            h("div.cols-2",
                panel(XN.t("nb.wiki.backlinks") + " (" + (back.pages.length + back.journal.length + back.tasks.length) + ")", "link",
                    h("div",
                        back.pages.length ? h("ul.list", back.pages.map(function (p) { return h("li", pageLink(p)); })) : h("p.muted.small", XN.t("nb.wiki.no_backlinks")),
                        back.journal.length ? h("div", h("div.nav-title", XN.t("nb.nav.journal")), h("ul.list", back.journal.map(function (j) { return h("li", h("a.row", { href: XN.router.href("notebook.journal", j.date) }, XN.icon("journal"), h("span.text", h("div.title", XN.i18n.date(j.date, "long"))))); }))) : null,
                        back.tasks.length ? h("div", h("div.nav-title", XN.t("nb.nav.tasks")), h("ul.list", back.tasks.map(function (t) { return h("li", h("a.row", { href: XN.router.href("notebook.tasks", t.id) }, XN.icon("tasks"), h("span.text", h("div.title", t.title)))); }))) : null)),
                panel(XN.t("nb.wiki.outgoing") + " (" + out.length + ")", "external", out.length ? h("ul.list", out.map(function (p) { return h("li", pageLink(p)); })) : h("p.muted.small", XN.t("nb.wiki.no_outgoing")))),
            h("div.cols-2",
                panel(XN.t("nb.wiki.outline"), "list", outline.children.length ? outline : h("p.muted.small", XN.t("nb.wiki.no_outline"))),
                panel(XN.t("nb.wiki.related"), "wand", related.length ? h("ul.list", related.map(function (r) { return h("li", h("a.row", { href: r.doc.route }, XN.icon("wiki"), h("span.text", h("div.title", r.doc.title), h("div.sub", r.doc.tags.join(", "))))); })) : h("p.muted.small", XN.t("nb.wiki.no_related")))));
    }

    function editPage(ctx, page) {
        const area = h("textarea", { rows: 22, "aria-label": XN.t("nb.wiki.source"), spellcheck: "false", style: { fontFamily: "var(--mono)", fontSize: "var(--fs-s)" } });
        area.value = page.body;
        const preview = h("div");
        const picker = h("select", { "aria-label": XN.t("nb.wiki.insert_link") }, h("option", { value: "" }, XN.t("nb.wiki.insert_link")),
            ctx.data.pages.map(function (p) { return h("option", { value: p.title }, p.title); }));
        function draw() { XN.md.mount(preview, area.value, mdOptions(null)); }
        area.addEventListener("input", XN.util.debounce(draw, 120));
        picker.addEventListener("change", function () {
            if (!picker.value) { return; }
            const at = area.selectionStart;
            area.value = area.value.slice(0, at) + "[[" + picker.value + "]]" + area.value.slice(area.selectionEnd);
            picker.value = "";
            draw();
            area.focus();
        });
        const titleInput = h("input", { type: "text", value: page.title, "aria-label": XN.t("nb.wiki.title"), style: { fontWeight: 700, minWidth: "240px" } });
        draw();
        return h("section.card",
            h("div.card-head", XN.icon("edit"), titleInput, h("span.grow"),
                h("button.btn", { type: "button", onclick: function () { ctx.go(XN.router.href("notebook.wiki", page.id)); } }, XN.t("ui.cancel")),
                h("button.btn.primary", { type: "button", onclick: function () {
                    page.body = area.value; page.title = titleInput.value.trim() || page.title; page.updated = XN.util.today();
                    nb.touch(); XN.ui.toast(XN.t("nb.wiki.saved")); ctx.go(XN.router.href("notebook.wiki", page.id));
                } }, XN.icon("check"), XN.t("ui.save"))),
            h("div.toolbar", picker, h("span.muted.small", XN.t("nb.wiki.edit_hint"))),
            h("div.cols-2", h("div", area), h("div.card", { style: { marginBottom: 0 } }, preview)));
    }

    function listAll(ctx) {
        return h("div.grid.nb-pagegrid", { style: { "--min": "240px" } }, ctx.data.pages.map(function (p) {
            return h("a.tile.nb-pagetile", { href: XN.router.href("notebook.wiki", p.id) }, h("div.title", p.title), h("div.muted.xs", p.folder), h("div.cluster", p.tags.slice(0, 3).map(function (t) { return XN.ui.chip("#" + t); })));
        }));
    }

    XN.views.register("notebook.wiki", {
        titleKey: "nb.nav.wiki", icon: "wiki", section: "main", order: 10, wide: true, count: function (ctx) { return ctx.data.pages.length; },
        render: function (ctx) {
            const p = ctx.params;
            if (p[0] === "new" && p[1]) { const created = nb.createPage(p[1], "blank"); XN.router.replace(XN.router.href("notebook.wiki", created.id, "edit")); return null; }
            const page = p[0] ? nb.page(p[0]) : null;
            const head = XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.wiki"), lead: XN.t("nb.wiki.lead"),
                actions: [h("a.btn.primary", { href: XN.router.href("notebook.templates") }, XN.icon("plus"), XN.t("nb.wiki.new")), h("a.btn", { href: XN.router.href("notebook.graph") }, XN.icon("graph"), XN.t("nb.nav.graph"))] });
            if (!page) {
                return h("div", head, p[0] ? XN.ui.empty(XN.t("nb.wiki.not_found"), "wiki") : listAll(ctx));
            }
            return h("div", head, h("div.split", sideList(ctx, page), h("div.split-main", p[1] === "edit" ? editPage(ctx, page) : readPage(ctx, page))));
        },
    });
})();
