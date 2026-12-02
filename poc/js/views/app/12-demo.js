/* xnote POC - application screens: debug trigger of every overlay, without a scenario. Route #/app/demo/<overlay>[/<arg>]:
   wipe/<usb|server|lock|idle|panic|duress|destruct>, neutral, passphrase, mcp-incoming, inbox, and every scenario of
   the panel (usb, usb-open, server-lost, server-back, lock, idle, panic, duress, duress-wipe, self-destruct, self-destruct-fast,
   countdown, sensitive-found, mcp-read, mcp-propose, mcp-full, mcp-append, mcp-sensitive). Each one only calls the existing hooks of XN.app
   (11-overlays.js, 02-parts.js, 13-scenarios.js). Linked from the POC toolbar ("Overlays"). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    const REASONS = ["usb", "server", "lock", "idle", "panic", "duress", "destruct"];
    const OTHERS = [
        { id: "neutral", icon: "panic" }, { id: "passphrase", icon: "lock" },
        { id: "mcp-incoming", icon: "bolt" }, { id: "inbox", icon: "inbox" },
    ];

    function lockedBase() {
        const list = app.install().bases.filter(function (b) { return app.isEncrypted(b) && !app.session.destroyed[b.id]; });
        return list[0] || null;
    }
    /* run one overlay; returns false for an unknown name */
    const RUN = {
        wipe: function (arg) { app.wipe(REASONS.indexOf(arg) >= 0 ? arg : "usb"); },
        neutral: function () { app.panic(); },
        passphrase: function () { const b = lockedBase(); if (b) { app.session.unlockedId = null; app.askPassphrase(b); } },
        "mcp-incoming": function () {
            const base = app.currentBase();
            app.settingsOf(base).mcp.enabled = true;
            app.mcpIncoming({ tool: "propose_edit", args: "Sensor calibration" });
        },
        inbox: function () { app.showInbox(); },
    };
    /* an overlay of the list above, or a scenario of the panel (13-scenarios.js) */
    app.demo = function (name, arg) {
        if (app.runScenario && app.runScenario(name)) { return true; }
        if (RUN[name]) { RUN[name](arg); return true; }
        return false;
    };

    XN.views.register("app.demo", {
        titleKey: "app.demo.menu", icon: "bolt", nav: false, layout: "full",
        render: function (ctx) {
            const name = ctx.params[0] || "";
            const arg = ctx.params[1] || "";
            const key = name + "/" + arg;
            if (!name) { ctx.local.fired = ""; } else if (ctx.local.fired !== key) {
                ctx.local.fired = key;
                setTimeout(function () { app.demo(name, arg); }, 0);
            }
            /* one dense list per group: a row opens the overlay or the scenario */
            const rows = function (items) {
                return XN.ui.list(items.map(function (it) { return { id: it.id, icon: it.icon, title: it.label, href: XN.router.href("app.demo", it.a, it.b), selected: key === it.a + "/" + (it.b || "") }; }), { dense: true });
            };
            const panel = function (title, icon, items) { return XN.ui.panel({ title: title, icon: icon, flush: true }, rows(items)); };
            return XN.ui.page({ eyebrow: XN.t("app.demo.eyebrow"), title: XN.t("app.demo.title"), lead: XN.t("app.demo.lead"), secondary: [{ label: XN.t("app.nav.bases"), icon: "database", href: XN.router.href("app.picker") }] },
                h("div.app-two",
                    panel(XN.t("app.demo.wipe"), "alert", REASONS.map(function (r) { return { id: "wipe-" + r, label: XN.t("app.wipe." + r + ".title"), icon: "alert", a: "wipe", b: r }; })),
                    panel(XN.t("app.demo.others"), "bolt", OTHERS.map(function (o) { return { id: o.id, label: XN.t("app.demo." + o.id), icon: o.icon, a: o.id }; }))),
                h("div.app-two", (app.GROUPS || []).map(function (g) {
                    return panel(XN.t("app.sc.group." + g), "bolt", app.SCENARIOS.filter(function (sc) { return sc.group === g; }).map(function (sc) { return { id: sc.id, label: XN.t("app.sc." + sc.id + ".title"), icon: sc.icon, a: sc.id }; }));
                })),
                h("div.callout", XN.t("app.demo.note")));
        },
    });

    XN.pocbar.add({
        id: "app-demo", order: 61,
        build: function () {
            const btn = app.pocButton("bolt", XN.t("app.demo.menu"), function () {
                const items = REASONS.map(function (r) { return { label: XN.t("app.demo.wipe") + ": " + r, icon: "alert", onClick: function () { XN.router.go(XN.router.href("app.demo", "wipe", r)); } }; });
                items.push("-");
                OTHERS.forEach(function (o) { items.push({ label: XN.t("app.demo." + o.id), icon: o.icon, onClick: function () { XN.router.go(XN.router.href("app.demo", o.id)); } }); });
                const menu = XN.ui.menu(btn, items);
                menu.style.top = Math.max(8, btn.getBoundingClientRect().top + window.scrollY - menu.offsetHeight - 6) + "px";
            }, { "aria-haspopup": "menu" });
            return btn;
        },
    });
})();
