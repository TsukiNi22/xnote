/* xnote POC - Vault > TOTP codes: live 6-digit codes with a 30 s ring. The generator is a deterministic FAKE built from the
   seed and the time step (not RFC 6238). The seed is unsealed into a Uint8Array for each tick and zeroed at once.
   Route: #/vault/totp. View id: vault.totp. Also exports XN.vault.totpWidget(entry) used by the entry view. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const vault = XN.vault;
    const L = vault.logic;

    function compute(entry) {
        const t = entry.totp;
        if (t.remote) { return vault.remoteTotp(entry); } // the seed stays on the server
        return vault.withBytes(vault.readSeed(entry), function (seed) { return L.totp(seed, vault.now(), { digits: t.digits, period: t.period }); });
    }

    /* live widget: ring + code + seconds left + copy */
    vault.totpWidget = function (entry) {
        const ring = vault.ring({ size: 54, stroke: 5 });
        const code = h("span.vault-code.num", "--- ---");
        const secs = h("span.vault-secs.num");
        const copy = h("button.icon-btn.sm", { type: "button", "aria-label": XN.t("vault.copy_field", { label: XN.t("vault.totp.code") }), title: XN.t("ui.copy"),
            onclick: function () { vault.copyText(compute(entry).code, XN.t("vault.totp.code"), entry.id); } }, XN.icon("copy"));
        const box = h("div.vault-totp", h("div.vault-ring-wrap", ring.svg, secs), h("div.vault-totp-main", code,
            h("div.muted.xs", XN.t("vault.totp.meta", { issuer: entry.totp.issuer, digits: entry.totp.digits, period: entry.totp.period }))), copy);
        let last = "";
        let at = 0;
        function paint() {
            const r = compute(entry);
            const key = r.code + ":" + r.remaining;
            ring.set(1 - r.fraction);
            if (key === last) { return; }
            last = key;
            code.textContent = L.groupCode(r.code);
            secs.textContent = String(r.remaining);
            box.classList.toggle("low", r.remaining <= 5);
        }
        paint();
        XN.util.whileConnected(box, function (now) {
            if (now - at < 150) { return; }
            at = now;
            paint();
        });
        return box;
    };

    XN.views.register("vault.totp", {
        titleKey: "vault.nav.totp", icon: "clock", section: "secrets", order: 20, wide: true, count: function (ctx) { return ctx.data.entries.filter(function (e) { return e.totp; }).length; },
        render: function (ctx) {
            const st = ctx.local;
            const ui = XN.ui;
            const grid = h("div.grid.vault-totp-grid", { style: { "--min": "290px" } });
            const total = ctx.data.entries.filter(function (e) { return e.totp; }).length;
            function fill() {
                XN.clear(grid);
                const list = XN.search.filter(ctx.data.entries.filter(function (e) { return e.totp; }), st.q || "", { fields: ["title", "user", { key: "issuer", get: function (e) { return e.totp.issuer; } }], keepOrder: true });
                toolbar.setCount(XN.t("vault.entries.count", { n: list.length, m: total }));
                if (!list.length) {
                    grid.appendChild(total ? ui.state({ kind: "noresults", query: st.q || "", onClear: function () { st.q = ""; ctx.refresh(); } }) : ui.state({ kind: "empty", icon: "clock", title: XN.t("vault.totp.none"), text: XN.t("vault.totp.none_text") }));
                    return;
                }
                list.forEach(function (e) {
                    grid.appendChild(ui.panel({ title: e.title, icon: vault.typeIcon(e.type), actions: [{ label: XN.t("ui.open"), icon: "external", ghost: true, sm: true, href: vault.href(e.id) }] },
                        e.user ? h("div.muted.xs.vault-totp-user", e.user) : null, vault.totpWidget(e)));
                });
            }
            const toolbar = ui.toolbar({ search: { value: st.q || "", placeholder: XN.t("vault.entries.search"), onInput: XN.util.debounce(function (v) { st.q = v; fill(); }, 150) }, count: "" });
            fill();
            return vault.page({ title: XN.t("vault.nav.totp"), lead: XN.t("vault.totp.lead"), wide: true }, toolbar, grid, h("div.callout.small", XN.t("vault.totp.note")));
        },
    });
})();
