/* xnote POC - Notebook > Wiki: Markdown pages with [[links]], backlinks, outline, related pages, live editor.
   Routes: #/notebook/wiki (table of pages), /wiki/<id> (read, list on the left), /wiki/<id>/edit, /wiki/new/<title> (create from a missing link).
   View id: notebook.wiki */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const nb = XN.notebook;
    const ui = XN.ui;
    const t = XN.t;

    function mdOptions(headings) {
        return { resolveLink: nb.resolve, headings: headings, idPrefix: "wk-", media: nb.media, onMedia: XN.viewers.open };
    }
    function tagChips(tags) { return tags.length ? h("span.cluster", tags.map(function (x) { return ui.tag("#" + x); })) : "-"; }
    function matches(ctx, p) {
        const st = ctx.local;
        const key = XN.search.core.fold(st.filter || "");
        return (!st.tag || p.tags.indexOf(st.tag) >= 0) && (!key || XN.search.core.fold(p.title + " " + p.folder + " " + p.tags.join(" ")).indexOf(key) >= 0);
    }
    /* search, tag filters and the count, above the list or table */
    function toolbar(ctx, count, redraw) {
        const st = ctx.local;
        const tags = nb.tagCounts();
        const filters = h("span.cluster", Object.keys(tags).sort(function (a, b) { return tags[b] - tags[a] || a.localeCompare(b); }).slice(0, 6).map(function (x) {
            return h("button.chip" + (st.tag === x ? ".on" : ""), { type: "button", "aria-pressed": st.tag === x ? "true" : "false", onclick: function () { st.tag = st.tag === x ? null : x; ctx.refresh(); } }, "#" + x);
        }));
        return ui.toolbar({ search: { value: st.filter || "", placeholder: t("nb.wiki.filter"), onInput: function (v) { st.filter = v; redraw(); } }, filters: filters, count: count });
    }

    /* the left list: pages of the filtered set, the current one selected */
    function sideList(ctx, current) {
        const st = ctx.local;
        const box = h("div.nb-side");
        const clear = function () { st.filter = ""; st.tag = null; ctx.refresh(); };
        const query = function () { return st.filter || (st.tag ? "#" + st.tag : ""); };
        const out = h("div");
        function draw() {
            XN.clear(out);
            const list = ctx.data.pages.filter(function (p) { return matches(ctx, p); }).sort(function (a, b) { return a.updated < b.updated ? 1 : -1; });
            out.appendChild(ui.list(list.map(function (p) {
                return { icon: p.pinned ? "star" : "wiki", title: p.title, sub: p.folder, selected: current && current.id === p.id, href: XN.router.href("notebook.wiki", p.id) };
            }), { dense: true, query: query(), onClear: clear, empty: query() ? null : ui.state({ kind: "empty", title: t("nb.wiki.none"), text: t("nb.wiki.none_text") }) }));
            if (st.setCount) { st.setCount(t("ui.of_total", { n: list.length, total: ctx.data.pages.length })); }
        }
        const bar = toolbar(ctx, "", draw);
        st.setCount = bar.setCount;
        box.appendChild(bar);
        box.appendChild(out);
        draw();
        return box;
    }

    function pageLink(p) {
        if (p.missing) { return { icon: "plus", title: p.title, sub: t("nb.wiki.missing"), href: XN.router.href("notebook.wiki", "new", p.title), badge: ui.tag(t("ui.create"), "warn") }; }
        return { icon: "wiki", title: p.title, sub: p.folder, href: XN.router.href("notebook.wiki", p.id) };
    }
    function emptyNote(text) { return h("p.muted.small.nb-note", text); }

    function readPage(ctx, page) {
        const headings = [];
        const body = h("div.nb-article");
        XN.md.mount(body, page.body, mdOptions(headings));
        const back = nb.backlinks(page);
        const out = nb.outgoing(page);
        const related = XN.search.engine("notebook").related("page:" + page.id, 4).filter(function (r) { return r.doc.section === "pages"; });
        const isOrphan = nb.orphans().indexOf(page) >= 0;
        const backItems = back.pages.map(pageLink)
            .concat(back.journal.map(function (j) { return { icon: "journal", title: XN.i18n.date(j.date, "long"), sub: t("nb.nav.journal"), href: XN.router.href("notebook.journal", j.date) }; }))
            .concat(back.tasks.map(function (x) { return { icon: "tasks", title: x.title, sub: t("nb.nav.tasks"), href: XN.router.href("notebook.tasks", x.id) }; }));
        const outline = headings.filter(function (x) { return x.level > 1; });
        const article = ui.panel({ title: page.title, icon: "wiki", actions: [
            { label: t("ui.edit"), icon: "edit", primary: true, onClick: function () { ctx.go(XN.router.href("notebook.wiki", page.id, "edit")); } },
            { label: t("nb.wiki.in_graph"), icon: "graph", href: XN.router.href("notebook.graph", page.id) }],
            footer: h("div.nb-foot", h("span.muted.xs", t("nb.wiki.delete_hint")), ui.action({ label: t("nb.wiki.delete"), icon: "trash", danger: true, sm: true, onClick: function () {
                ui.confirmDanger(t("nb.wiki.delete_title", { title: page.title }), t("nb.wiki.delete_text", { n: back.pages.length }), function () {
                    ctx.data.pages.splice(ctx.data.pages.indexOf(page), 1); nb.touch(); ui.toast(t("nb.wiki.deleted")); ctx.go(XN.router.href("notebook.wiki"));
                }, t("nb.wiki.delete"));
            } })) },
            ui.props([{ k: t("nb.wiki.folder"), v: page.folder }, { k: t("nb.wiki.updated_k"), v: XN.i18n.date(page.updated) }, { k: t("nb.wiki.tags"), v: tagChips(page.tags) },
                { k: t("nb.wiki.id"), v: page.id, mono: true, copy: true }, isOrphan ? { k: t("nb.wiki.status"), v: ui.tag(t("nb.wiki.orphan"), "warn") } : null]), body);
        const meta = h("div.nb-meta",
            ui.panel({ title: t("nb.wiki.backlinks") + " (" + backItems.length + ")", icon: "link", flush: true }, backItems.length ? ui.list(backItems, { dense: true }) : emptyNote(t("nb.wiki.no_backlinks"))),
            ui.panel({ title: t("nb.wiki.outgoing") + " (" + out.length + ")", icon: "external", flush: true }, out.length ? ui.list(out.map(pageLink), { dense: true }) : emptyNote(t("nb.wiki.no_outgoing"))),
            ui.panel({ title: t("nb.wiki.outline"), icon: "list", flush: true }, outline.length ? ui.list(outline.map(function (x) {
                return { title: x.text, icon: "hash", onClick: function () { const el = document.getElementById(x.id); if (el) { el.scrollIntoView({ behavior: "smooth", block: "start" }); } } };
            }), { dense: true }) : emptyNote(t("nb.wiki.no_outline"))),
            ui.panel({ title: t("nb.wiki.related"), icon: "wand", flush: true }, related.length ? ui.list(related.map(function (r) { return { icon: "wiki", title: r.doc.title, sub: r.doc.tags.join(", "), href: r.doc.route }; }), { dense: true }) : emptyNote(t("nb.wiki.no_related"))));
        return h("div.stack-l", article, meta);
    }

    function editPage(ctx, page) {
        const area = h("textarea.nb-source", { rows: 22, "aria-label": t("nb.wiki.source"), spellcheck: "false" });
        area.value = page.body;
        const preview = h("div.nb-article");
        const picker = h("select", { "aria-label": t("nb.wiki.insert_link") }, h("option", { value: "" }, t("nb.wiki.insert_link")), ctx.data.pages.map(function (p) { return h("option", { value: p.title }, p.title); }));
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
        const titleInput = h("input", { type: "text", value: page.title, "aria-label": t("nb.wiki.title"), class: "nb-title-input" });
        draw();
        return h("div.stack-l",
            ui.panel({ title: t("nb.wiki.title"), icon: "edit", actions: [
                { label: t("ui.cancel"), onClick: function () { ctx.go(XN.router.href("notebook.wiki", page.id)); } },
                { label: t("ui.save"), icon: "check", primary: true, onClick: function () {
                    page.body = area.value; page.title = titleInput.value.trim() || page.title; page.updated = XN.util.today();
                    nb.touch(); ui.toast(t("nb.wiki.saved")); ctx.go(XN.router.href("notebook.wiki", page.id));
                } }] }, titleInput),
            ui.toolbar({ filters: picker, count: t("nb.wiki.edit_hint") }),
            h("div.nb-edit", ui.panel({ title: t("nb.wiki.source"), icon: "code", flush: true }, area), ui.panel({ title: t("nb.wiki.preview"), icon: "eye" }, preview)));
    }

    function listAll(ctx) {
        const st = ctx.local;
        st.sort = st.sort || { key: "updated", dir: "desc" };
        const out = h("div");
        function draw() {
            XN.clear(out);
            const rows = ctx.data.pages.filter(function (p) { return matches(ctx, p); }).sort(function (a, b) {
                const k = st.sort.key;
                const av = k === "tags" ? a.tags.length : String(a[k]);
                const bv = k === "tags" ? b.tags.length : String(b[k]);
                return (av < bv ? -1 : av > bv ? 1 : 0) * (st.sort.dir === "desc" ? -1 : 1);
            });
            if (st.setCount) { st.setCount(t("ui.of_total", { n: rows.length, total: ctx.data.pages.length })); }
            out.appendChild(ui.table({
                caption: t("nb.nav.wiki"), rows: rows, rowId: function (r) { return r.id; }, sort: st.sort, onSort: function (key, dir) { st.sort = { key: key, dir: dir }; draw(); },
                onRow: function (r) { ctx.go(XN.router.href("notebook.wiki", r.id)); },
                cols: [
                    { key: "title", label: t("nb.wiki.col_title"), sortable: true, render: function (r) { return h("a", { href: XN.router.href("notebook.wiki", r.id) }, (r.pinned ? "★ " : "") + r.title); } },
                    { key: "folder", label: t("nb.wiki.folder"), sortable: true },
                    { key: "tags", label: t("nb.wiki.tags"), sortable: true, render: function (r) { return tagChips(r.tags); } },
                    { key: "updated", label: t("nb.wiki.updated_k"), sortable: true, align: "num", render: function (r) { return XN.i18n.date(r.updated); } },
                ],
                actions: function (r) { return [{ label: t("ui.edit"), icon: "edit", onClick: function () { ctx.go(XN.router.href("notebook.wiki", r.id, "edit")); } }]; },
                query: st.filter || (st.tag ? "#" + st.tag : ""), onClear: function () { st.filter = ""; st.tag = null; ctx.refresh(); },
                empty: st.filter || st.tag ? null : ui.state({ kind: "empty", title: t("nb.wiki.none"), text: t("nb.wiki.none_text"), action: { label: t("nb.wiki.new"), icon: "plus", href: XN.router.href("notebook.templates") } }),
            }));
        }
        const bar = toolbar(ctx, "", draw);
        st.setCount = bar.setCount;
        draw();
        return h("div.stack", bar, out);
    }

    XN.views.register("notebook.wiki", {
        titleKey: "nb.nav.wiki", icon: "wiki", section: "main", order: 10, wide: true, count: function (ctx) { return ctx.data.pages.length; },
        render: function (ctx) {
            const p = ctx.params;
            if (p[0] === "new" && p[1]) { const created = nb.createPage(p[1], "blank"); XN.router.replace(XN.router.href("notebook.wiki", created.id, "edit")); return null; }
            const page = p[0] ? nb.page(p[0]) : null;
            const primary = { label: t("nb.wiki.new"), icon: "plus", href: XN.router.href("notebook.templates") };
            if (!page) {
                return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.wiki"), lead: t("nb.wiki.lead"), primary: primary, secondary: [{ label: t("nb.nav.graph"), icon: "graph", href: XN.router.href("notebook.graph") }] },
                    p[0] ? ui.state({ kind: "error", title: t("nb.wiki.not_found"), icon: "wiki", action: { label: t("nb.nav.wiki"), href: XN.router.href("notebook.wiki") } }) : listAll(ctx));
            }
            return ui.page({ eyebrow: t("mode.notebook") + " / " + t("nb.nav.wiki"), title: page.title, lead: page.folder + " - " + t("nb.wiki.updated", { date: XN.i18n.date(page.updated) }), primary: p[1] === "edit" ? null : primary, wide: true },
                ui.split({ side: sideList(ctx, page), main: p[1] === "edit" ? editPage(ctx, page) : readPage(ctx, page), sideWidth: "280px", sideBox: false }));
        },
    });
})();
