/* xnote POC - Vault > Home: counts by type, health (weak / reused / expired / expiring), recent entries.
   Route: #/vault/home. View id: vault.home */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;

    function tile(icon, value, label, href, cls) {
        return h("a.tile.vault-tile" + (cls ? "." + cls : ""), { href: href }, XN.icon(icon), h("span.vault-tile-label", label), h("div.vault-big", String(value)));
    }

    function entryRow(e, audit) {
        const flags = vault.flagsOf(e, audit);
        return h("li", h("a.row", { href: vault.href(e.id) }, XN.icon(vault.typeIcon(e.type)),
            h("span.text", h("div.title", e.title), h("div.sub", vault.typeLabel(e.type) + " · " + XN.t("vault.updated", { date: vault.fmtDate(e.updated) }))),
            flags.slice(0, 2).map(vault.flagBadge), e.favorite ? XN.icon("star") : null));
    }

    XN.views.register("vault.home", {
        titleKey: "vault.nav.home", icon: "home", section: "main", order: 0,
        render: function (ctx) {
            const d = ctx.data;
            const audit = vault.audit();
            const flags = XN.state.flags();
            const counts = XN.util.groupBy(d.entries, function (e) { return e.type; });
            const types = Object.keys(d.typeIcon).filter(function (t) { return counts[t]; });
            const recent = d.entries.slice().sort(function (a, b) { return a.updated < b.updated ? 1 : -1; }).slice(0, 6);
            const favorites = d.entries.filter(function (e) { return e.favorite; });
            const ring = vault.ring({ size: 84, stroke: 8 });
            ring.set(audit.score / 100);
            const tone = audit.score >= 80 ? "ok" : (audit.score >= 55 ? "mid" : "bad");

            const health = XN.ui.card(XN.t("vault.home.health"), h("div.stack-l",
                h("div.vault-score." + tone, ring.svg, h("div.num", String(audit.score)), h("div", h("b", XN.t("vault.home.score_" + tone)), h("div.muted.small", vault.scoreNote(audit)))),
                h("div.grid", { style: { "--min": "150px" } },
                    tile("alert", audit.weak.length, XN.t("vault.audit.weak"), XN.router.href("vault.audit"), audit.weak.length ? "warn" : ""),
                    tile("copy", audit.reused.length, XN.t("vault.audit.reused"), XN.router.href("vault.audit"), audit.reused.length ? "warn" : ""),
                    tile("clock", audit.old.length, XN.t("vault.audit.old"), XN.router.href("vault.audit"), ""),
                    tile("key", audit.expired.length, XN.t("vault.audit.expired"), XN.router.href("vault.audit"), audit.expired.length ? "warn" : ""),
                    tile("calendar", audit.soon.length, XN.t("vault.audit.soon"), XN.router.href("vault.audit"), "")),
                h("div.cluster", h("a.btn", { href: XN.router.href("vault.audit") }, XN.icon("shield"), XN.t("vault.home.open_audit")),
                    h("a.btn", { href: XN.router.href("vault.leaks"), title: XN.t("vault.lk.link_help") }, XN.icon("fingerprint"), XN.t("vault.lk.link")))));

            const typeGrid = XN.ui.card(XN.t("vault.home.by_type"), h("div.grid", { style: { "--min": "150px" } },
                tile("key", d.entries.length, XN.t("vault.home.all"), XN.router.href("vault.entries")),
                types.map(function (t) { return tile(d.typeIcon[t], counts[t].length, vault.typeLabel(t), XN.router.href("vault.entries", t)); })));

            const protect = XN.ui.card(XN.t("vault.home.protection"), h("div.stack",
                h("div.cluster", XN.ui.levelBadge(XN.state.get("level")), XN.ui.badge(flags.encrypted ? XN.t("level.encrypted") : XN.t("status.clear"), "ok"), flags.sensitive ? XN.ui.badge(XN.t("level.sensitive"), "warn") : null),
                h("p.small.muted", XN.t(flags.sensitive ? "vault.home.protect_sensitive" : "vault.home.protect_plain")),
                h("ul.vault-ticks.small",
                    h("li", XN.t("vault.home.tick_hold")),
                    h("li", XN.t("vault.home.tick_clip", { n: vault.settings.clipSeconds })),
                    h("li", vault.settings.lockSeconds ? XN.t("vault.home.tick_lock", { n: Math.round(vault.settings.lockSeconds / 60 * 10) / 10 }) : XN.t("vault.home.tick_lock_never"))),
                h("a.btn", { href: XN.router.href("vault.security") }, XN.icon("settings"), XN.t("vault.nav.security"))));

            return h("div",
                vault.header(d.base.name, XN.t("vault.home.lead"), h("a.btn.primary", { href: XN.router.href("vault.generator") }, XN.icon("wand"), XN.t("vault.nav.generator"))),
                h("div.cols-2", h("div", health, protect), h("div", typeGrid)),
                h("div.cols-2",
                    XN.ui.card(XN.t("vault.home.recent"), h("ul.list", recent.map(function (e) { return entryRow(e, audit); }))),
                    XN.ui.card(XN.t("vault.home.favorites"), h("ul.list", favorites.map(function (e) { return entryRow(e, audit); })))));
        },
    });
})();
