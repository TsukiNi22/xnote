/* xnote POC - Notebook > Bookmarks: saved links with a simulated cleaned reader view (xnote would fetch the page, strip
   scripts / trackers, show it in a sandboxed frame and archive it with a date + fingerprint).
   Search + list on the left, the reader / details of the selected bookmark on the right.
   Route: #/notebook/bookmarks[/<id>]. View id: notebook.bookmarks */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const ui = XN.ui;
    const t = XN.t;

    function fingerprint(bm) { return XN.viewers.fingerprint(bm); } // 64 hex, identical to the reader's archive evidence

    function details(bm) {
        return ui.props([
            { k: t("nb.bm.url"), v: bm.url, mono: true, copy: true },
            { k: t("nb.bm.site"), v: bm.site },
            { k: t("nb.bm.saved"), v: XN.i18n.date(bm.saved) },
            { k: t("nb.bm.archive"), v: bm.archived ? t("nb.bm.archived_on", { date: XN.i18n.date(bm.archivedAt || bm.saved) }) : t("nb.bm.not_archived"), tone: bm.archived ? "ok" : "warn" },
            { k: t("nb.bm.fingerprint"), v: bm.archived ? "sha256:" + fingerprint(bm) : "-", mono: true, copy: bm.archived ? "sha256:" + fingerprint(bm) : null },
            { k: t("nb.bm.blocked"), v: t("nb.bm.blocked_n", { n: bm.blocked }) },
            { k: t("nb.bm.proxy"), v: t("nb.bm.proxy_none") },
        ]);
    }

    function askDelete(ctx, bm) {
        ui.confirmDanger(t("nb.bm.delete_title", { title: bm.title }), t("nb.bm.delete_text"), function () {
            ctx.data.bookmarks.splice(ctx.data.bookmarks.indexOf(bm), 1);
            XN.notebook.touch(); ui.toast(t("nb.bm.deleted")); ctx.go(XN.router.href("notebook.bookmarks"));
        });
    }

    XN.views.register("notebook.bookmarks", {
        titleKey: "nb.nav.bookmarks", icon: "bookmark", section: "library", order: 20, wide: true, count: function (ctx) { return ctx.data.bookmarks.length; },
        render: function (ctx) {
            const st = ctx.local;
            const all = ctx.data.bookmarks;
            const addBtn = { label: t("nb.bm.add"), icon: "plus", onClick: function () { ui.toast(t("ui.simulated")); } };
            if (!all.length) {
                return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.bookmarks"), lead: t("nb.bm.lead"), wide: true, primary: addBtn },
                    ui.state({ kind: "empty", icon: "bookmark", title: t("nb.bm.none"), text: t("nb.bm.none_text"), action: addBtn }));
            }
            const bm = XN.util.byId(all, ctx.params[0] || st.sel) || all[0];
            st.sel = bm.id;
            st.tab = st.tab || "reader";
            const sensitive = XN.state.flags().sensitive;
            const listBox = h("div");
            const count = h("span.muted.xs");
            function matches() {
                const q = String(st.q || "").trim();
                const local = function () { return !q ? all : XN.search.filter(all, q, { fields: [{ key: "title" }, { key: "site", weight: 0.85 }, { key: "tags", weight: 0.8, get: function (b) { return b.tags.join(" "); } }] }); };
                return XN.searchApi.rank({ id: "nb.bookmarks", kinds: "bookmarks", q: q, list: all, idOf: function (b) { return b.id; }, local: local,
                    redraw: function () { if (String(st.q || "").trim() === q && listBox.isConnected !== false) { fillList(); } } });
            }
            function fillList() {
                XN.clear(listBox);
                const rows = matches();
                count.textContent = t("nb.bm.count", { n: rows.length });
                listBox.appendChild(ui.list(rows.map(function (b) {
                    return { icon: "bookmark", title: b.title, sub: b.site + " - " + XN.i18n.date(b.saved), badge: b.archived ? ui.tag(t("nb.bm.archived_short"), "ok") : null, selected: b.id === bm.id, href: XN.router.href("notebook.bookmarks", b.id) };
                }), { dense: true, query: st.q || "", onClear: function () { st.q = ""; ctx.refresh(); } }));
            }
            fillList();
            const side = h("div.nb-side-pad", h("div.nb-side-bar", ui.searchField({ server: { field: "word", kinds: "bookmarks", mode: "notebook" }, value: st.q || "", placeholder: t("nb.bm.search"), onInput: function (v) { st.q = v; fillList(); }, items: function () { return all.map(function (b) { return { label: b.title, sub: b.site, keywords: b.tags.join(" "), icon: "bookmark" }; }); } }), count), listBox);

            let body;
            if (st.tab === "reader") {
                if (sensitive && !st.allow) {
                    body = ui.state({ kind: "empty", icon: "eye", title: t("nb.bm.sensitive_off"), action: { label: t("nb.bm.load_anyway"), icon: "eye", onClick: function () { st.allow = true; ctx.refresh(); } } });
                } else {
                    body = XN.viewers.reader(bm, { onArchive: bm.archived ? null : function () { bm.archived = true; bm.archivedAt = XN.util.today(); XN.notebook.touch(); ui.toast(t("nb.bm.archived")); ctx.refresh(); } });
                }
            } else { body = details(bm); }

            const main = ui.panel({ title: bm.title, icon: "bookmark", actions: [
                { label: t("nb.bm.open_original"), icon: "external", onClick: function () { ui.toast(t("nb.bm.open_blocked")); } },
                bm.archived ? null : { label: t("nb.bm.archive_now"), icon: "archive", onClick: function () { bm.archived = true; bm.archivedAt = XN.util.today(); XN.notebook.touch(); ui.toast(t("nb.bm.archived")); ctx.refresh(); } },
            ].filter(Boolean), footer: [h("span.grow", t("nb.bm.delete_hint")), ui.action({ label: t("ui.delete"), icon: "trash", danger: true, sm: true, onClick: function () { askDelete(ctx, bm); } })] },
                h("div.cluster.small.muted.nb-bm-meta", h("code", bm.url), ui.copyButton(bm.url, t("nb.bm.url")), bm.tags.map(function (tg) { return ui.tag("#" + tg); })),
                h("p", bm.excerpt),
                ui.tabs([{ value: "reader", label: t("nb.bm.tab_reader"), icon: "book" }, { value: "details", label: t("nb.bm.tab_details"), icon: "fingerprint" }], st.tab, function (v) { st.tab = v; ctx.refresh(); }), body);
            return ui.page({ eyebrow: t("mode.notebook"), title: t("nb.nav.bookmarks"), lead: t("nb.bm.lead"), wide: true, primary: addBtn },
                ui.split({ sideWidth: "320px", side: side, main: main }));
        },
    });
})();
