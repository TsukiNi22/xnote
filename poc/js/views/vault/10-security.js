/* xnote POC - Vault > Security: protection level (Restricted / Custom: encrypted is forced on, only sensitive can be switched),
   clipboard delay, auto-lock, lock now, and a live counter of the secret buffers (alive / zeroed).
   Route: #/vault/security. View id: vault.security */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;

    function levelCard(ctx) {
        const level = XN.state.get("level");
        const custom = XN.state.get("custom");
        const flags = XN.state.flags();
        const seg = XN.ui.seg(["restricted", "custom"].map(function (l) { return { value: l, label: XN.t("level." + l), title: XN.t("level.desc." + l) }; }), level, function (v) {
            XN.state.set({ level: v });
            ctx.refresh();
        }, XN.t("poc.level"));
        const parts = [h("p.small.muted", XN.t("vault.sec.level_text")), seg];
        if (level === "custom") {
            parts.push(h("div.vault-switches",
                h("label.vault-check.off", h("input", { type: "checkbox", checked: true, disabled: true, "aria-describedby": "vault-enc-why" }), h("span", XN.t("level.encrypted"), " ", XN.ui.badge(XN.t("vault.sec.forced"), "accent"))),
                h("label.vault-check", h("input", { type: "checkbox", checked: !!custom.sensitive, onchange: function (ev) { XN.state.set({ custom: { encrypted: true, sensitive: ev.target.checked } }); ctx.refresh(); } }), h("span", XN.t("level.sensitive")))),
                h("p.small.muted#vault-enc-why", XN.icon("info"), " ", XN.t("vault.sec.encrypted_why")));
        } else {
            parts.push(h("p.small.muted", XN.t("vault.sec.restricted_text")));
        }
        parts.push(h("div.cluster", XN.ui.badge(flags.encrypted ? XN.t("level.encrypted") : XN.t("status.clear"), flags.encrypted ? "ok" : "warn"), XN.ui.badge(flags.sensitive ? XN.t("level.sensitive") : XN.t("vault.sec.not_sensitive"), flags.sensitive ? "warn" : ""),
            h("span.small.muted", XN.t("vault.sec.no_open"))));
        if (flags.sensitive) { parts.push(h("div.callout.warn", XN.icon("fingerprint"), " ", XN.t("vault.sec.sensitive_text"))); }
        return XN.ui.card(XN.t("vault.sec.level"), h("div.stack-l", parts));
    }

    XN.views.register("vault.security", {
        titleKey: "vault.nav.security", icon: "settings", section: "tools", order: 40,
        render: function (ctx) {
            const clipSel = h("select", { "aria-label": XN.t("vault.sec.clip"), onchange: function (ev) { vault.settings.clipSeconds = Number(ev.target.value); ctx.refresh(); } },
                vault.CLIP_CHOICES.map(function (n) { return h("option", { value: n, selected: vault.settings.clipSeconds === n }, XN.t("vault.seconds", { n: n })); }));
            const lockSel = h("select", { "aria-label": XN.t("vault.sec.lock"), onchange: function (ev) { vault.settings.lockSeconds = Number(ev.target.value); vault.touch(); ctx.refresh(); } },
                vault.LOCK_CHOICES.map(function (n) { return h("option", { value: n, selected: vault.settings.lockSeconds === n }, n === 0 ? XN.t("vault.sec.lock_never") : (n < 120 ? XN.t("vault.seconds", { n: n }) : XN.t("vault.minutes", { n: n / 60 }))); }));
            const idle = h("span.num");
            function paintIdle() {
                const left = vault.idleLeft();
                idle.textContent = left === null ? XN.t("vault.sec.lock_never") : XN.util.fmtTime(Math.ceil(left));
            }
            paintIdle();
            XN.util.whileConnected(idle, paintIdle);
            const bufAlive = h("b.num");
            const bufZero = h("b.num");
            const copies = h("b.num");
            function paintBuffers() {
                bufAlive.textContent = String(vault.stats.alive);
                bufZero.textContent = String(vault.stats.zeroed);
                copies.textContent = String(vault.stats.copies);
            }
            paintBuffers();
            XN.util.whileConnected(bufAlive, paintBuffers);
            const overrides = Object.keys(vault.entryClip);

            return h("div", vault.header(XN.t("vault.nav.security"), XN.t("vault.sec.lead")),
                h("div.cols-2", h("div", levelCard(ctx),
                    XN.ui.card(XN.t("vault.sec.copy_title"), h("div.stack-l", XN.ui.field(XN.t("vault.sec.clip"), clipSel), h("p.small.muted", XN.t("vault.sec.clip_text")),
                        overrides.length ? h("div", h("b.small", XN.t("vault.sec.overrides")), h("ul.list", overrides.map(function (id) {
                            const e = vault.entry(id);
                            return h("li", h("a.row", { href: vault.href(id) }, XN.icon(vault.typeIcon(e.type)), h("span.text", h("div.title", e.title)), h("span.meta", XN.t("vault.seconds", { n: vault.entryClip[id] }))));
                        }))) : h("p.small.muted", XN.t("vault.sec.no_overrides"))))),
                    h("div", XN.ui.card(XN.t("vault.sec.lock_title"), h("div.stack-l", XN.ui.field(XN.t("vault.sec.lock"), lockSel), h("p.small.muted", XN.t("vault.sec.lock_text")),
                        h("div.cluster", h("span.muted.small", XN.t("vault.sec.idle_left")), idle), vault.lockButton())),
                        XN.ui.card(XN.t("vault.sec.buffers_title"), h("div.stack-l", h("p.small.muted", XN.t("vault.sec.buffers_text")),
                            h("dl.kv.vault-kv", h("dt", XN.t("vault.sec.buf_alive")), h("dd", bufAlive), h("dt", XN.t("vault.sec.buf_zeroed")), h("dd", bufZero),
                                h("dt", XN.t("vault.sec.buf_copies")), h("dd", copies), h("dt", XN.t("vault.sec.buf_sealed")), h("dd", String(vault.stats.sealed))),
                            h("p.small.muted", XN.t("vault.sec.no_storage"))))))
            );
        },
    });
})();
