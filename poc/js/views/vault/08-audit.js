/* xnote POC - Vault > Audit: weak, reused and old passwords, expired and expiring keys, rotation reminders, with an action on each.
   Route: #/vault/audit. View id: vault.audit */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;

    const TILE_ICON = { expired: "key", soon: "calendar", rotation: "refresh", weak: "alert", reused: "copy", old: "clock" };

    XN.views.register("vault.audit", {
        titleKey: "vault.nav.audit", icon: "shield", section: "secrets", order: 25, wide: true,
        count: function () { const a = vault.audit(); return a.weak.length + a.reused.length + a.expired.length; },
        render: function (ctx) {
            const st = ctx.local;
            st.snoozed = st.snoozed || {};
            const a = vault.audit();
            const ring = vault.ring({ size: 96, stroke: 9 });
            ring.set(a.score / 100);
            const tone = a.score >= 80 ? "ok" : (a.score >= 55 ? "mid" : "bad");

            function open(e) { return h("a.btn.sm", { href: vault.href(e.id) }, XN.icon("external"), XN.t("ui.open")); }
            function snooze(kind, e) {
                return h("button.btn.sm.ghost", { type: "button", onclick: function () { st.snoozed[kind + ":" + e.id] = true; XN.ui.toast(XN.t("vault.audit.snoozed", { title: e.title })); ctx.refresh(); } }, XN.icon("clock"), XN.t("vault.audit.snooze"));
            }
            function change(e) { return h("a.btn.sm.primary", { href: XN.router.href("vault.generator") }, XN.icon("wand"), XN.t("vault.audit.change")); }
            function rotate(e) { return h("button.btn.sm.primary", { type: "button", onclick: function () { vault.rotateKey(e); ctx.refresh(); } }, XN.icon("refresh"), XN.t("vault.key.rotate_now")); }

            /* section: items [{id, ...}], describe(item) -> text, actions(entry, item) -> nodes */
            function section(kind, icon, items, describe, actions) {
                const rows = items.filter(function (it) { return !st.snoozed[kind + ":" + it.id]; });
                const body = rows.length ? h("ul.list", rows.map(function (it) {
                    const e = vault.entry(it.id);
                    return h("li", h("div.row.vault-audit-row", XN.icon(vault.typeIcon(e.type)),
                        h("span.text", h("a.title", { href: vault.href(e.id) }, e.title), h("div.sub.wrap", describe(it, e))),
                        h("span.vault-actions", actions(e, it))));
                })) : h("p.muted.small", XN.t("vault.audit.none"));
                return XN.ui.card(null, h("div", h("div.card-head", XN.icon(icon), h("h2", XN.t("vault.audit." + kind)), h("span.badge" + (rows.length ? ".warn" : ".ok"), String(rows.length))),
                    h("p.small.muted", XN.t("vault.audit." + kind + "_help")), body), { id: "audit-" + kind });
            }

            const sections = [
                section("expired", "key", a.expired, function (it) { return XN.t("vault.audit.expired_row", { n: Math.abs(it.days) }); }, function (e) { return [e.type === "apikey" ? rotate(e) : null, open(e)]; }),
                section("soon", "calendar", a.soon, function (it) { return XN.t("vault.audit.soon_row", { n: it.days }); }, function (e) { return [open(e), snooze("soon", e)]; }),
                section("rotation", "refresh", a.rotation, function (it, e) { return XN.t("vault.audit.rotation_row", { n: Math.abs(it.days), every: e.rotateEvery }); }, function (e) { return [rotate(e), open(e)]; }),
                section("weak", "alert", a.weak, function (it, e) { return XN.t("vault.audit.weak_row", { bits: vault.num(it.bits) }) + " · " + e._pw.issues.map(function (i) { return XN.t("vault.issue." + i); }).join(", "); }, function (e) { return [change(e), open(e)]; }),
                section("reused", "copy", a.reused, function (it, e) {
                    return XN.t("vault.audit.reused_row", { names: vault.reusedWith(e).map(function (id) { return vault.entry(id).title; }).join(", ") });
                }, function (e) { return [change(e), open(e)]; }),
                section("old", "clock", a.old, function (it) { return XN.t("vault.audit.old_row", { n: it.days }); }, function (e) { return [change(e), open(e), snooze("old", e)]; }),
            ];

            return h("div", vault.header(XN.t("vault.nav.audit"), XN.t("vault.audit.lead"), h("a.btn", { href: XN.router.href("vault.leaks"), title: XN.t("vault.lk.link_help") }, XN.icon("fingerprint"), XN.t("vault.lk.link"))),
                h("section.card.vault-audit-top", h("div.vault-score." + tone, ring.svg, h("div.num", String(a.score)),
                    h("div", h("b", XN.t("vault.home.score_" + tone)), h("div.muted.small", vault.scoreNote(a)))),
                    h("div.grid", { style: { "--min": "172px" } },
                        ["expired", "soon", "rotation", "weak", "reused", "old"].map(function (k) {
                            return h("a.tile.vault-tile" + (a[k].length && k !== "soon" ? ".warn" : ""), { href: "#/vault/audit", onclick: function (ev) { ev.preventDefault(); const t = document.getElementById("audit-" + k); if (t) { t.scrollIntoView({ block: "start" }); } } },
                                XN.icon(TILE_ICON[k]), h("span.vault-tile-label", XN.t("vault.audit." + k)), h("div.vault-big", String(a[k].length)));
                        }))),
                sections);
        },
    });
})();
