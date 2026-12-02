/* xnote POC - application screens: settings > Protections. Panic key (Esc x3), USB unplugged, server lost, screen lock,
   inactivity lock, duress passphrase and what it does, failures before self-destruct. Each protection can be tried
   with a "Simulate" button (the wipe screens are drawn by 11-overlays.js). Registers XN.app.sections.protections. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    function toggle(ctx, prot, key, title, text) {
        return h("label.app-switch", h("input", { type: "checkbox", checked: !!prot[key], onchange: function (ev) { prot[key] = ev.target.checked; ctx.refresh(); } }),
            h("span", h("b", title), h("small", text)));
    }
    function sim(label, run) { return { label: label, icon: "bolt", onClick: run }; }

    /* a number field with its range checked while typing: the value is only stored when it is valid */
    function numberField(label, value, min, max, help, disabled, onValid) {
        const input = h("input", { type: "number", min: String(min), max: String(max), value: String(value), disabled: !!disabled, style: { width: "7em" } });
        const f = XN.ui.field(label, input, { help: help });
        function draw() {
            const n = Number(input.value);
            const bad = !input.value || !isFinite(n) || n < min || n > max || Math.floor(n) !== n;
            f.setError(bad ? XN.t("app.set.err.range", { min: min, max: max }) : "");
            if (!bad) { onValid(n); }
        }
        input.addEventListener("input", draw);
        draw();
        return f.el;
    }

    app.sections.protections = function (ctx, base, set) {
        const prot = set.prot;
        const flags = app.baseFlags(base);

        /* the four wipe triggers: one row each, on / off, and a way to try it */
        const triggers = [
            { key: "panic", title: XN.t("app.prot.panic"), text: XN.t("app.prot.panic_text"), run: function () { app.panic(); } },
            { key: "usb", title: XN.t("app.prot.usb"), text: XN.t("app.prot.usb_text"), run: function () { app.usbUnplugged(); } },
            { key: "serverLost", title: XN.t("app.prot.server"), text: XN.t("app.prot.server_text"), run: function () { app.serverLost(); } },
            { key: "screenLock", title: XN.t("app.prot.screen"), text: XN.t("app.prot.screen_text"), run: function () { app.screenLocked(); } },
        ];
        const panels = [XN.ui.panel({ title: XN.t("app.prot.title"), icon: "shield", flush: true },
            h("div.app-pad", h("p.muted.small", XN.t("app.prot.lead")),
                flags.sensitive ? h("div.callout", XN.icon("fingerprint"), " ", XN.t("app.prot.sensitive_note")) : h("div.callout", XN.t("app.prot.calm_note"))),
            XN.ui.table({
                caption: XN.t("app.prot.title"), rows: triggers, rowId: function (r) { return r.key; },
                cols: [
                    { key: "title", label: XN.t("app.prot.col.trigger"), render: function (r) { return h("span.stack", h("b", r.title), h("span.muted.xs", r.text)); } },
                    { key: "on", label: XN.t("app.prot.col.state"), render: function (r) {
                        return h("label.cluster.app-radio", h("input", { type: "checkbox", checked: !!prot[r.key], "aria-label": r.title, onchange: function (ev) { prot[r.key] = ev.target.checked; ctx.refresh(); } }),
                            XN.ui.dot(prot[r.key] ? "ok" : "", XN.t(prot[r.key] ? "app.prot.on" : "app.prot.off")));
                    } },
                ],
                actions: function (r) { return [sim(XN.t("app.prot.sim"), r.run)]; },
            }))];

        panels.push(XN.ui.panel({ title: XN.t("app.prot.idle"), icon: "clock", actions: [sim(XN.t("app.prot.sim"), function () { app.wipe("idle"); })] },
            h("div.stack-l", toggle(ctx, prot, "idle", XN.t("app.prot.idle_on"), XN.t("app.prot.idle_text")),
                numberField(XN.t("app.prot.idle_min"), prot.idleMin, 1, 240, XN.t("app.prot.idle_help"), !prot.idle, function (n) { prot.idleMin = n; }))));

        /* duress passphrase: the new one is checked while typing (6 characters at least), saved by the footer button */
        const duressInput = h("input", { type: "password", autocomplete: "off", placeholder: XN.t("app.prot.duress_ph"), disabled: !prot.duress });
        const duressField = XN.ui.field(XN.t("app.install.duress.field"), duressInput, { help: XN.t("app.prot.duress_help") });
        const save = h("button.btn.primary", { type: "button", disabled: true }, XN.icon("check"), XN.t("ui.save"));
        function drawDuress() {
            const v = duressInput.value;
            const bad = v.length > 0 && v.length < 6;
            duressField.setError(bad ? XN.t("app.set.err.pass_short") : "");
            save.disabled = !v || bad;
        }
        duressInput.addEventListener("input", drawDuress);
        save.addEventListener("click", function () {
            if (!duressInput.value || duressInput.value.length < 6) { return; }
            base.demoDuress = duressInput.value;
            XN.ui.toast(XN.t("app.prot.duress_saved"));
            duressInput.value = "";
            drawDuress();
        });
        drawDuress();
        panels.push(XN.ui.panel({ title: XN.t("app.prot.duress"), icon: "eye", footer: prot.duress ? [h("span.muted.small", XN.t("app.prot.duress_demo", { pass: base.demoDuress || app.DEMO.duress })), h("span.grow"), save] : null },
            h("div.stack-l",
                h("p.muted.small", XN.t("app.install.duress.lead")),
                toggle(ctx, prot, "duress", XN.t("app.install.duress.enable"), XN.t("app.prot.duress_text")),
                prot.duress ? h("div.stack-l", duressField.el,
                    h("div.app-opts", { role: "radiogroup", "aria-label": XN.t("app.install.duress.action") }, ["decoy", "wipe"].map(function (k) {
                        return app.optTile({ icon: k === "decoy" ? "eye" : "trash", title: XN.t("app.duress.action." + k), text: XN.t("app.duress.action." + k + "_text"), on: prot.duressAction === k, onClick: function () { prot.duressAction = k; ctx.refresh(); } });
                    }))) : null)));

        panels.push(XN.ui.panel({ title: XN.t("app.prot.failures"), icon: "alert", tone: "warn", actions: [sim(XN.t("app.prot.sim_fail"), function () { app.countdown(base, { max: prot.maxFailures }); })] },
            h("div.stack-l",
                h("p.muted.small", XN.t("app.install.failures.lead")),
                h("div.callout.warn", h("b", XN.t("app.install.failures.warn_title")), h("p", XN.t("app.install.failures.warn"))),
                numberField(XN.t("app.install.failures.field"), prot.maxFailures, 1, 50, XN.t("app.prot.failures_help"), false, function (n) { prot.maxFailures = n; base.maxFailures = n; }))));
        return h("div.stack-l", panels);
    };
})();
