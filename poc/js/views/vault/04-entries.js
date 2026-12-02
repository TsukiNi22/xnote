/* xnote POC - Vault > Entries: a toolbar (search, type, sort, favorites) above a split - the entry list on the left, the selected entry on the right
   (fields, secrets, checks: vault.entryPanels, 05-entry.js). Route: #/vault/entries[/<type>]. View id: vault.entries */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const ui = XN.ui;
    const t = XN.t;
    const fold = XN.search.core.fold;

    XN.views.register("vault.entries", {
        titleKey: "vault.nav.entries", icon: "key", section: "main", order: 10, wide: true, count: function (ctx) { return ctx.data.entries.length; },
        render: function (ctx) {
            const st = ctx.local;
            const d = ctx.data;
            if (ctx.params[0]) { st.type = ctx.params[0]; } else if (!st.type) { st.type = "all"; }
            st.sort = st.sort || "title";
            const audit = vault.audit();
            const counts = XN.util.groupBy(d.entries, function (e) { return e.type; });
            const side = h("div");
            const main = h("div.stack-l.vault-detail");

            /* the entries that pass the search, the type and the favorites filters, in the chosen order */
            function rows() {
                const key = fold(st.q || "");
                return d.entries.filter(function (e) {
                    return (st.type === "all" || e.type === st.type) && (!st.fav || e.favorite) && (!key || fold(e.title + " " + (e.user || "") + " " + (e.url || "") + " " + e.tags.join(" ")).indexOf(key) >= 0);
                }).sort(function (a, b) {
                    if (st.sort === "updated") { return a.updated < b.updated ? 1 : -1; }
                    if (st.sort === "type") { return a.type === b.type ? a.title.localeCompare(b.title) : (a.type < b.type ? -1 : 1); }
                    return a.title.localeCompare(b.title);
                });
            }
            function item(e) {
                const flag = vault.flagsOf(e, audit)[0];
                return { id: e.id, title: e.title, icon: vault.typeIcon(e.type), selected: st.sel === e.id, badge: flag ? vault.flagBadge(flag) : (e.favorite ? ui.tag(t("vault.entry.favorite")) : null),
                    sub: [e.user, e.url ? e.url.replace(/^https?:\/\//, "") : vault.typeLabel(e.type)].filter(Boolean).join(" · "), onClick: function () { st.sel = e.id; fill(); } };
            }
            function resetFilters() { st.q = ""; st.type = "all"; st.fav = false; if (ctx.params[0]) { XN.router.replace(XN.router.href("vault.entries")); } else { ctx.refresh(); } }
            function fill() {
                const list = rows();
                if (!list.some(function (e) { return e.id === st.sel; })) { st.sel = list.length ? list[0].id : null; }
                const count = toolbar.querySelector(".tb-count");
                if (count) { count.textContent = t("vault.entries.count", { n: list.length, m: d.entries.length }); }
                XN.clear(side);
                side.appendChild(ui.list(list.map(item), { dense: true, empty: ui.state({ kind: "empty", icon: "search", title: t("ui.no_results"), text: t("ui.no_results_text"),
                    action: { label: t("vault.entries.reset"), icon: "close", onClick: resetFilters } }) }));
                XN.clear(main);
                const e = st.sel ? XN.util.byId(d.entries, st.sel) : null;
                if (!e) { main.appendChild(ui.state({ kind: "empty", icon: "key", title: t("vault.entries.pick"), text: t("vault.entries.pick_text") })); return; }
                vault.entryPanels(e, ctx, { split: true, onDeleted: function () { st.sel = null; ctx.refresh(); } }).forEach(function (p) { main.appendChild(p); });
            }

            const typeSel = h("select", { "aria-label": t("vault.entries.type"), onchange: function (ev) { st.type = ev.target.value; if (ctx.params[0]) { XN.router.replace(XN.router.href("vault.entries")); } else { fill(); } } },
                [h("option", { value: "all", selected: st.type === "all" }, t("ui.all") + " (" + d.entries.length + ")")].concat(Object.keys(d.typeIcon).filter(function (k) { return counts[k]; }).map(function (k) {
                    return h("option", { value: k, selected: st.type === k }, vault.typeLabel(k) + " (" + counts[k].length + ")");
                })));
            const sortSel = h("select", { "aria-label": t("vault.entries.sort"), onchange: function (ev) { st.sort = ev.target.value; fill(); } },
                ["title", "updated", "type"].map(function (k) { return h("option", { value: k, selected: st.sort === k }, t("vault.entries.sort_" + k)); }));
            const favChip = ui.chip(t("vault.entries.favorites"), { on: !!st.fav, onClick: function () { st.fav = !st.fav; ctx.refresh(); } });
            const toolbar = ui.toolbar({ search: { value: st.q || "", placeholder: t("vault.entries.search"), onInput: XN.util.debounce(function (v) { st.q = v; fill(); }, 150) }, filters: [typeSel, favChip, sortSel], count: "" });
            fill();

            return vault.page({ title: t("vault.nav.entries"), lead: t("vault.entries.lead"), wide: true, primary: { label: t("vault.entries.add"), icon: "plus", href: XN.router.href("vault.form", "new") } },
                toolbar, ui.split({ side: side, main: main, sideWidth: "340px" }));
        },
    });
})();
