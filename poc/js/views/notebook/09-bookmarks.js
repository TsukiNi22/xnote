/* xnote POC - Notebook > Bookmarks: saved links with a simulated cleaned reader view (xnote would fetch the page, strip
   scripts / trackers, show it in a sandboxed frame and archive it with a date + fingerprint).
   Route: #/notebook/bookmarks[/<id>]. View id: notebook.bookmarks */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;

    function fingerprint(bm) {
        let out = "";
        const rnd = XN.util.rng(bm.id + bm.url);
        for (let i = 0; i < 32; i += 1) { out += Math.floor(rnd() * 16).toString(16); }
        return out;
    }

    XN.views.register("notebook.bookmarks", {
        titleKey: "nb.nav.bookmarks", icon: "bookmark", section: "library", order: 20, wide: true, count: function (ctx) { return ctx.data.bookmarks.length; },
        render: function (ctx) {
            const st = ctx.local;
            const list = ctx.data.bookmarks;
            const selId = ctx.params[0] || st.sel || list[0].id;
            st.sel = selId;
            const bm = XN.util.byId(list, selId) || list[0];
            const sensitive = XN.state.flags().sensitive;
            st.tab = st.tab || "reader";
            const side = h("div.split-side", h("ul.list", list.map(function (b) {
                return h("li", h("a.row" + (b.id === bm.id ? ".on" : ""), { href: XN.router.href("notebook.bookmarks", b.id) }, XN.icon("bookmark"),
                    h("span.text", h("div.title", b.title), h("div.sub", b.site + " · " + XN.i18n.date(b.saved))), b.archived ? XN.icon("archive") : null));
            })));
            let body;
            if (st.tab === "reader") {
                if (sensitive && !st.allow) {
                    body = h("div.callout.warn", h("p", XN.t("nb.bm.sensitive_off")), h("button.btn", { type: "button", onclick: function () { st.allow = true; ctx.refresh(); } }, XN.icon("eye"), XN.t("nb.bm.load_anyway")));
                } else {
                    body = XN.viewers.reader(bm, { onArchive: bm.archived ? null : function () { bm.archived = true; bm.archivedAt = XN.util.today(); XN.notebook.touch(); XN.ui.toast(XN.t("nb.bm.archived")); ctx.refresh(); } });
                }
            } else {
                body = h("dl.kv", h("dt", XN.t("nb.bm.url")), h("dd", h("code", bm.url)), h("dt", XN.t("nb.bm.site")), h("dd", bm.site), h("dt", XN.t("nb.bm.saved")), h("dd", XN.i18n.date(bm.saved)),
                    h("dt", XN.t("nb.bm.archive")), h("dd", bm.archived ? XN.t("nb.bm.archived_on", { date: XN.i18n.date(bm.archivedAt || bm.saved) }) : XN.t("nb.bm.not_archived")),
                    h("dt", XN.t("nb.bm.fingerprint")), h("dd", h("code", bm.archived ? "sha256:" + fingerprint(bm) : "-")),
                    h("dt", XN.t("nb.bm.blocked")), h("dd", XN.t("nb.bm.blocked_n", { n: bm.blocked })), h("dt", XN.t("nb.bm.proxy")), h("dd", XN.t("nb.bm.proxy_none")));
            }
            const main = h("div.split-main", h("section.card",
                h("div.card-head", h("h2", bm.title), h("button.btn", { type: "button", onclick: function () { XN.ui.toast(XN.t("nb.bm.open_blocked")); } }, XN.icon("external"), XN.t("nb.bm.open_original"))),
                h("div.cluster.small.muted", { style: { marginBottom: "10px" } }, h("code", bm.url), bm.tags.map(function (t) { return XN.ui.chip("#" + t); })),
                h("p", bm.excerpt),
                XN.ui.tabs([{ value: "reader", label: XN.t("nb.bm.tab_reader"), icon: "book" }, { value: "details", label: XN.t("nb.bm.tab_details"), icon: "fingerprint" }], st.tab, function (v) { st.tab = v; ctx.refresh(); }), body));
            return h("div", XN.ui.pageHeader({ eyebrow: XN.t("mode.notebook"), title: XN.t("nb.nav.bookmarks"), lead: XN.t("nb.bm.lead"),
                actions: h("button.btn.primary", { type: "button", onclick: function () { XN.ui.toast(XN.t("ui.simulated")); } }, XN.icon("plus"), XN.t("nb.bm.add")) }), h("div.split", side, main));
        },
    });
})();
