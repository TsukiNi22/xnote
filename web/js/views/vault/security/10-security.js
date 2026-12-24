/* xnote POC - Vault > Security: protection level (Restricted / Custom: encrypted is forced on, only sensitive can be switched),
   clipboard delay, auto-lock, lock now, and a live counter of the secret buffers (alive / zeroed).
   Route: #/vault/security. View id: vault.security */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const ui = XN.ui;
    const t = XN.t;

    function levelPanel(ctx) {
        const level = XN.state.get("level");
        const custom = XN.state.get("custom");
        const flags = XN.state.flags();
        const seg = ui.seg(["restricted", "custom"].map(function (l) { return { value: l, label: t("level." + l), title: t("level.desc." + l) }; }), level, function (v) {
            XN.state.set({ level: v });
            ctx.refresh();
        }, t("poc.level"));
        const parts = [h("p.small.muted", t("vault.sec.level_text")), seg];
        if (level === "custom") {
            parts.push(h("div.vault-switches",
                h("label.vault-check.off", h("input", { type: "checkbox", checked: true, disabled: true, "aria-describedby": "vault-enc-why" }), h("span", t("level.encrypted"), " ", ui.tag(t("vault.sec.forced"), "accent"))),
                h("label.vault-check", h("input", { type: "checkbox", checked: !!custom.sensitive, onchange: function (ev) { XN.state.set({ custom: { encrypted: true, sensitive: ev.target.checked } }); ctx.refresh(); } }), h("span", t("level.sensitive")))),
                h("p.small.muted#vault-enc-why", XN.icon("info"), " ", t("vault.sec.encrypted_why")));
        } else {
            parts.push(h("p.small.muted", t("vault.sec.restricted_text")));
        }
        parts.push(h("div.cluster", ui.tag(flags.encrypted ? t("level.encrypted") : t("status.clear"), flags.encrypted ? "ok" : "warn"), ui.tag(flags.sensitive ? t("level.sensitive") : t("vault.sec.not_sensitive"), flags.sensitive ? "warn" : ""),
            h("span.small.muted", t("vault.sec.no_open"))));
        if (flags.sensitive) { parts.push(h("div.callout.warn.small", XN.icon("fingerprint"), " ", t("vault.sec.sensitive_text"))); }
        return ui.panel({ title: t("vault.sec.level"), icon: "shield" }, h("div.stack-l", parts));
    }

    XN.views.register("vault.security", {
        titleKey: "vault.nav.security", icon: "settings", section: "tools", order: 40,
        render: function (ctx) {
            const clipSel = h("select", { "aria-label": t("vault.sec.clip"), onchange: function (ev) { vault.settings.clipSeconds = Number(ev.target.value); ctx.refresh(); } },
                vault.CLIP_CHOICES.map(function (n) { return h("option", { value: n, selected: vault.settings.clipSeconds === n }, t("vault.seconds", { n: n })); }));
            const lockSel = h("select", { "aria-label": t("vault.sec.lock"), onchange: function (ev) { vault.settings.lockSeconds = Number(ev.target.value); vault.touch(); ctx.refresh(); } },
                vault.LOCK_CHOICES.map(function (n) { return h("option", { value: n, selected: vault.settings.lockSeconds === n, disabled: vault.lockRefused(n) }, n === 0 ? t("vault.sec.lock_never") : (n < 120 ? t("vault.seconds", { n: n }) : t("vault.minutes", { n: n / 60 }))); }));
            const idle = h("span.num");
            function paintIdle() {
                const left = vault.idleLeft();
                idle.textContent = left === null ? t("vault.sec.lock_never") : XN.util.fmtTime(Math.ceil(left));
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

            const clipPanel = ui.panel({ title: t("vault.sec.copy_title"), icon: "copy" }, h("div.stack-l", ui.field(t("vault.sec.clip"), clipSel, { help: t("vault.sec.clip_text") }),
                overrides.length ? ui.section(t("vault.sec.overrides"), null, ui.list(overrides.map(function (id) {
                    const e = vault.entry(id);
                    return { title: e.title, icon: vault.typeIcon(e.type), href: vault.href(id), meta: t("vault.seconds", { n: vault.entryClip[id] }) };
                }), { dense: true })) : h("p.small.muted", t("vault.sec.no_overrides"))));
            const lockPanel = ui.panel({ title: t("vault.sec.lock_title"), icon: "lock" },
                h("div.stack-l", ui.field(t("vault.sec.lock"), lockSel, { help: t("vault.sec.lock_text") + (vault.lockRefused(0) ? " " + t("vault.sec.lock_paired") : "") }), ui.props([{ k: t("vault.sec.idle_left"), v: idle }])));
            const bufPanel = ui.panel({ title: t("vault.sec.buffers_title"), icon: "database" }, h("div.stack-l", h("p.small.muted", t("vault.sec.buffers_text")),
                ui.props([{ k: t("vault.sec.buf_alive"), v: bufAlive }, { k: t("vault.sec.buf_zeroed"), v: bufZero }, { k: t("vault.sec.buf_copies"), v: copies }, { k: t("vault.sec.buf_sealed"), v: String(vault.stats.sealed) }]),
                h("p.small.muted", t("vault.sec.no_storage"))));
            return vault.page({ title: t("vault.nav.security"), lead: t("vault.sec.lead") },
                h("div.cols-2", h("div.stack-l", levelPanel(ctx), clipPanel), h("div.stack-l", lockPanel, bufPanel)));
        },
    });
})();
