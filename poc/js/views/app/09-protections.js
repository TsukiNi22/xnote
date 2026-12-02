/* xnote POC - application screens: settings > Protections. Panic key (Esc x3), USB unplugged, server lost, screen lock,
   inactivity lock, duress passphrase and what it does, failures before self-destruct. Each protection can be tried
   with a "Simulate" button (the wipe screens are drawn by 11-overlays.js). Registers XN.app.sections.protections. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    function toggle(ctx, prot, key, title, text, extra) {
        return h("div.app-prot", h("label.app-switch", h("input", { type: "checkbox", checked: !!prot[key], onchange: function (ev) { prot[key] = ev.target.checked; ctx.refresh(); } }),
            h("span", h("b", title), h("small", text))), extra || null);
    }
    function sim(label, run) {
        return h("button.btn.sm", { type: "button", onclick: run }, XN.icon("bolt"), label);
    }

    app.sections.protections = function (ctx, base, set) {
        const prot = set.prot;
        const flags = app.baseFlags(base);
        const cards = [];
        cards.push(XN.ui.card(XN.t("app.prot.title"), h("div.stack-l",
            h("p.muted", XN.t("app.prot.lead")),
            flags.sensitive ? h("div.callout", XN.icon("fingerprint"), " ", XN.t("app.prot.sensitive_note")) : h("div.callout", XN.t("app.prot.calm_note")),
            toggle(ctx, prot, "panic", XN.t("app.prot.panic"), XN.t("app.prot.panic_text"), sim(XN.t("app.prot.sim"), function () { app.panic(); })),
            toggle(ctx, prot, "usb", XN.t("app.prot.usb"), XN.t("app.prot.usb_text"), sim(XN.t("app.prot.sim"), function () { app.usbUnplugged(); })),
            toggle(ctx, prot, "serverLost", XN.t("app.prot.server"), XN.t("app.prot.server_text"), sim(XN.t("app.prot.sim"), function () { app.serverLost(); })),
            toggle(ctx, prot, "screenLock", XN.t("app.prot.screen"), XN.t("app.prot.screen_text"), sim(XN.t("app.prot.sim"), function () { app.screenLocked(); })))));

        const minutes = h("input", { type: "number", min: "1", max: "240", value: String(prot.idleMin), disabled: !prot.idle, "aria-label": XN.t("app.prot.idle_min"), style: { width: "6em" }, oninput: function (ev) { prot.idleMin = Math.max(1, Math.min(240, Number(ev.target.value) || prot.idleMin)); } });
        cards.push(XN.ui.card(XN.t("app.prot.idle"), h("div.stack-l",
            toggle(ctx, prot, "idle", XN.t("app.prot.idle_on"), XN.t("app.prot.idle_text")),
            h("div.cluster", { style: { alignItems: "flex-end" } }, XN.ui.field(XN.t("app.prot.idle_min"), minutes),
                sim(XN.t("app.prot.sim"), function () { app.wipe("idle"); })))));

        const duressInput = h("input", { type: "password", autocomplete: "off", placeholder: XN.t("app.prot.duress_ph"), "aria-label": XN.t("app.install.duress.field"), disabled: !prot.duress, style: { width: "100%" } });
        cards.push(XN.ui.card(XN.t("app.prot.duress"), h("div.stack-l",
            h("p.muted.small", XN.t("app.install.duress.lead")),
            toggle(ctx, prot, "duress", XN.t("app.install.duress.enable"), XN.t("app.prot.duress_text")),
            prot.duress ? h("div.stack-l",
                XN.ui.field(XN.t("app.install.duress.field"), duressInput),
                h("div.app-opts", { role: "radiogroup", "aria-label": XN.t("app.install.duress.action") }, ["decoy", "wipe"].map(function (k) {
                    return app.optTile({ icon: k === "decoy" ? "eye" : "trash", title: XN.t("app.duress.action." + k), text: XN.t("app.duress.action." + k + "_text"), on: prot.duressAction === k, onClick: function () { prot.duressAction = k; ctx.refresh(); } });
                })),
                h("div.cluster",
                    h("button.btn.primary", { type: "button", onclick: function () {
                        if (duressInput.value) { base.demoDuress = duressInput.value; }
                        XN.ui.toast(XN.t("app.prot.duress_saved"));
                        duressInput.value = "";
                    } }, XN.icon("check"), XN.t("ui.save")),
                    h("span.muted.small", XN.t("app.prot.duress_demo", { pass: base.demoDuress || app.DEMO.duress })))) : null)));

        const max = h("input", { type: "number", min: "1", max: "50", value: String(prot.maxFailures), "aria-label": XN.t("app.install.failures.field"), style: { width: "6em" }, oninput: function (ev) { prot.maxFailures = Math.max(1, Math.min(50, Number(ev.target.value) || prot.maxFailures)); base.maxFailures = prot.maxFailures; } });
        cards.push(XN.ui.card(XN.t("app.prot.failures"), h("div.stack-l",
            h("p.muted.small", XN.t("app.install.failures.lead")),
            h("div.callout.warn", h("b", XN.t("app.install.failures.warn_title")), h("p", XN.t("app.install.failures.warn"))),
            h("div.cluster", { style: { alignItems: "flex-end" } }, XN.ui.field(XN.t("app.install.failures.field"), max),
                sim(XN.t("app.prot.sim_fail"), function () { app.countdown(base, { max: prot.maxFailures }); })))));
        return h("div", cards);
    };
})();
