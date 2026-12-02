/* xnote POC - application screens: debug trigger of every overlay, without a scenario. Route #/app/demo/<overlay>[/<arg>]:
   wipe/<usb|server|lock|idle|panic|duress|destruct>, neutral, countdown, passphrase, mcp-incoming, inbox. Each one only
   calls the existing hooks of XN.app (11-overlays.js, 02-parts.js). Linked from the POC toolbar ("Overlays"). */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    const REASONS = ["usb", "server", "lock", "idle", "panic", "duress", "destruct"];
    const OTHERS = [
        { id: "neutral", icon: "panic" }, { id: "countdown", icon: "alert" }, { id: "passphrase", icon: "lock" },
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
        countdown: function () { app.countdown(lockedBase()); },
        passphrase: function () { const b = lockedBase(); if (b) { app.session.unlockedId = null; app.askPassphrase(b); } },
        "mcp-incoming": function () {
            const base = app.currentBase();
            app.settingsOf(base).mcp.enabled = true;
            app.mcpIncoming({ tool: "propose_edit", args: "Sensor calibration" });
        },
        inbox: function () { app.showInbox(); },
    };
    app.demo = function (name, arg) { if (!RUN[name]) { return false; } RUN[name](arg); return true; };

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
            const link = function (label, icon, a, b) { return h("a.btn", { href: XN.router.href("app.demo", a, b) }, XN.icon(icon), label); };
            return h("div.app-screen",
                XN.ui.pageHeader({ eyebrow: XN.t("app.demo.eyebrow"), title: XN.t("app.demo.title"), lead: XN.t("app.demo.lead") }),
                XN.ui.card(XN.t("app.demo.wipe"), h("div.cluster", REASONS.map(function (r) { return link(XN.t("app.wipe." + r + ".title"), "alert", "wipe", r); }))),
                XN.ui.card(XN.t("app.demo.others"), h("div.cluster", OTHERS.map(function (o) { return link(XN.t("app.demo." + o.id), o.icon, o.id); }))),
                h("div.callout", XN.t("app.demo.note")));
        },
    });

    XN.pocbar.add({
        id: "app-demo", order: 61,
        build: function () {
            const btn = h("button.btn.sm", { type: "button", "aria-haspopup": "menu", onclick: function () {
                const items = REASONS.map(function (r) { return { label: XN.t("app.demo.wipe") + ": " + r, icon: "alert", onClick: function () { XN.router.go(XN.router.href("app.demo", "wipe", r)); } }; });
                items.push("-");
                OTHERS.forEach(function (o) { items.push({ label: XN.t("app.demo." + o.id), icon: o.icon, onClick: function () { XN.router.go(XN.router.href("app.demo", o.id)); } }); });
                const menu = XN.ui.menu(btn, items);
                menu.style.top = Math.max(8, btn.getBoundingClientRect().top + window.scrollY - menu.offsetHeight - 6) + "px";
            } }, XN.icon("bolt"), XN.t("app.demo.menu"));
            return btn;
        },
    });
})();
