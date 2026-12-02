/* xnote POC - Vault > Entries: the list with filters by type, a search box and secure quick copy.
   Route: #/vault/entries[/<type>]. View id: vault.entries */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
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
            const list = h("ul.list.vault-list");

            function fill() {
                const key = fold(st.q || "");
                XN.clear(list);
                let rows = d.entries.filter(function (e) {
                    return (st.type === "all" || e.type === st.type) && (!key || fold(e.title + " " + (e.user || "") + " " + (e.url || "") + " " + e.tags.join(" ")).indexOf(key) >= 0);
                });
                rows.sort(function (a, b) {
                    if (st.sort === "updated") { return a.updated < b.updated ? 1 : -1; }
                    if (st.sort === "type") { return a.type === b.type ? a.title.localeCompare(b.title) : (a.type < b.type ? -1 : 1); }
                    return a.title.localeCompare(b.title);
                });
                if (!rows.length) { list.appendChild(h("li", XN.ui.empty(XN.t("vault.entries.none"), "key"))); return; }
                rows.forEach(function (e) {
                    const pw = vault.field(e, "password");
                    const flags = vault.flagsOf(e, audit);
                    list.appendChild(h("li.vault-li",
                        h("a.row", { href: vault.href(e.id) }, XN.icon(vault.typeIcon(e.type)),
                            h("span.text", h("div.title", e.title, e.favorite ? XN.icon("star", 14) : null),
                                h("div.sub", [vault.typeLabel(e.type), e.user, e.url ? e.url.replace(/^https?:\/\//, "") : null, vault.folderName(e.folder)].filter(Boolean).join(" · "))),
                            h("span.vault-flags", flags.slice(0, 3).map(vault.flagBadge))),
                        h("div.vault-quick",
                            e.user ? h("button.btn.sm", { type: "button", onclick: function () { vault.copyText(e.user, XN.t("vault.field.login"), e.id); } }, XN.icon("copy"), XN.t("vault.entries.copy_login")) : null,
                            pw && pw.sealed ? h("button.btn.sm", { type: "button", onclick: function () { vault.copyBytes(vault.readField(pw), XN.t("vault.field.password"), e.id); } }, XN.icon("key"), XN.t("vault.entries.copy_password")) : null)));
                });
            }
            fill();

            const types = [{ value: "all", label: XN.t("ui.all") + " " + d.entries.length }].concat(Object.keys(d.typeIcon).filter(function (t) { return counts[t]; }).map(function (t) {
                return { value: t, label: vault.typeLabel(t) + " " + counts[t].length };
            }));
            const chips = h("div.cluster.vault-types", types.map(function (t) {
                return XN.ui.chip(t.label, { on: st.type === t.value, onClick: function () { st.type = t.value; if (ctx.params[0]) { XN.router.replace(XN.router.href("vault.entries")); } else { ctx.refresh(); } } });
            }));
            return h("div", vault.header(XN.t("vault.nav.entries"), XN.t("vault.entries.lead"),
                    h("button.btn.primary", { type: "button", onclick: function () { XN.ui.toast(XN.t("ui.simulated")); } }, XN.icon("plus"), XN.t("vault.entries.add"))),
                h("div.toolbar", h("input", { type: "search", class: "grow", placeholder: XN.t("vault.entries.search"), "aria-label": XN.t("vault.entries.search"), value: st.q || "",
                        oninput: XN.util.debounce(function (ev) { st.q = ev.target.value; fill(); }, 150) }),
                    h("select", { "aria-label": XN.t("vault.entries.sort"), onchange: function (ev) { st.sort = ev.target.value; fill(); } },
                        ["title", "updated", "type"].map(function (k) { return h("option", { value: k, selected: st.sort === k }, XN.t("vault.entries.sort_" + k)); }))),
                chips, h("section.card.vault-card-list", list), h("div.callout.small", XN.t("vault.entries.note")));
        },
    });
})();
