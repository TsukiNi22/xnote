/* xnote POC - application screens: launch (the "main app" role: no base next to the program, ex: installed by dnf).
   Finds bases on the system or in a chosen folder (FAKE scan results). Only Open bases can be opened; encrypted and
   sensitive ones are refused with a warning. Buttons: install, migration. Views: app.home (redirect), app.launch. */
(function () {
    "use strict";

    const XN = window.XN;
    const h = XN.h;
    const app = XN.app;

    /* "#/app" alone: the picker of the install next to the program */
    XN.views.register("app.home", {
        titleKey: "app.nav.bases", icon: "home", nav: false, layout: "full",
        render: function () {
            setTimeout(function () { XN.router.replace(XN.router.href("app.picker")); }, 0);
            return null;
        },
    });

    function scanInstalls(local) {
        if (local.scan.kind === "system") { return app.installs(); }
        const hit = app.data().scanFolders.filter(function (f) { return f.path === local.scan.folder; })[0];
        const inst = hit && hit.install ? XN.util.byId(app.installs(), hit.install) : null;
        return inst ? [inst] : [];
    }

    /* why a base is refused by the main app */
    function refusal(base) {
        const flags = app.baseFlags(base);
        return flags.sensitive ? "sensitive" : "encrypted";
    }

    function foundRow(base, labels) {
        const flags = app.baseFlags(base);
        const label = labels[base.id];
        if (!flags.encrypted) {
            return h("li", h("div.row", { style: { cursor: "default" } }, XN.icon(app.modeIcon(base.mode)),
                h("div.text", h("div.title", label), h("div.sub", app.modeName(base.mode) + " · " + base.size)),
                XN.ui.levelBadge(base.level),
                h("button.btn.sm.primary", { type: "button", onclick: function () { app.openBase(base); } }, XN.icon("unlock"), XN.t("ui.open"))));
        }
        const why = refusal(base);
        return h("li", h("div.row.app-refused", { style: { cursor: "default" } }, XN.icon("lock"),
            h("div.text", h("div.title", label, " ", app.clearMark(base)), h("div.sub", XN.t("app.launch.refused." + why))),
            XN.ui.levelBadge(base.level),
            h("button.btn.sm", { type: "button", onclick: function () { app.sensitiveFound(base); } }, XN.icon("alert"), XN.t("app.launch.why"))));
    }

    function installCard(inst) {
        const labels = app.baseLabels(inst.bases);
        return XN.ui.card(null, h("div",
            h("div.cluster", { style: { marginBottom: "8px" } }, XN.icon(app.kindIcon(inst.kind)), h("code", inst.path), XN.ui.badge(app.osLabel(inst.os)),
                XN.ui.badge(app.tn("app.launch.bases", inst.bases.length))),
            h("ul.list", inst.bases.map(function (b) { return foundRow(b, labels); }))));
    }

    function chooseFolder(ctx) {
        const input = h("input", { type: "text", placeholder: "/home/demo/xnote", "aria-label": XN.t("app.launch.folder_path"), style: { width: "100%" }, value: ctx.local.folder || "" });
        function pick(path) { api.close(); startScan(ctx, "folder", path); }
        const api = XN.ui.modal({
            title: XN.t("app.launch.choose"), width: 520,
            body: h("div.stack-l",
                h("p.muted.small", XN.t("app.launch.choose_note")),
                h("div.stack", app.data().scanFolders.map(function (f) {
                    return h("button.row", { type: "button", onclick: function () { pick(f.path); } }, XN.icon("folder"), h("span.text", h("span.title.mono", f.path)));
                })),
                XN.ui.field(XN.t("app.launch.folder_path"), input)),
            actions: [{ label: XN.t("ui.cancel") }, { label: XN.t("app.launch.scan_folder"), primary: true, close: false, onClick: function () { pick(input.value.trim() || "/home/demo/xnote"); } }],
        });
    }

    function startScan(ctx, kind, folder) {
        ctx.local.folder = folder || ctx.local.folder;
        ctx.local.scan = { kind: kind, folder: folder || null, state: "running", pct: 0, step: 0 };
        ctx.refresh();
        const steps = [20, 45, 70, 100].map(function (pct, i) {
            return [kind === "system" ? 450 : 250, function () { ctx.local.scan.pct = pct; ctx.local.scan.step = i; if (pct === 100) { ctx.local.scan.state = "done"; } ctx.refresh(); }];
        });
        app.runSteps("app.launch", steps);
    }

    function results(ctx) {
        const scan = ctx.local.scan;
        if (!scan) { return XN.ui.empty(XN.t("app.launch.idle"), "search"); }
        if (scan.state === "running") {
            return h("div.stack", h("div.cluster", XN.icon("refresh"), h("span", scan.kind === "system" ? XN.t("app.launch.scanning_system", { dir: ["/home", "/media", "/mnt", "/srv"][scan.step] || "/srv" }) : XN.t("app.launch.scanning_folder", { dir: scan.folder }))),
                app.progress(scan.pct, XN.t("app.launch.scanning")));
        }
        const installs = scanInstalls(ctx.local);
        if (!installs.length) { return XN.ui.empty(XN.t("app.launch.none", { dir: scan.folder }), "folder"); }
        const total = installs.reduce(function (n, i) { return n + i.bases.length; }, 0);
        const locked = installs.reduce(function (n, i) { return n + i.bases.filter(function (b) { return app.isEncrypted(b); }).length; }, 0);
        return h("div.stack-l",
            h("p.small", app.tn("app.launch.found", total, { installs: installs.length })),
            locked ? h("div.callout.warn", h("b", XN.t("app.launch.warn_title")), h("p", app.tn("app.launch.warn_text", locked))) : null,
            installs.map(installCard));
    }

    XN.views.register("app.launch", {
        titleKey: "app.nav.launch", icon: "home", nav: false, layout: "full",
        render: function (ctx) {
            const busy = ctx.local.scan && ctx.local.scan.state === "running";
            return h("div.app-screen",
                XN.ui.pageHeader({ eyebrow: XN.t("app.launch.eyebrow"), title: XN.t("app.launch.title"), lead: XN.t("app.launch.lead") }),
                h("div.cols-2",
                    XN.ui.card(XN.t("app.launch.install_title"), h("div.stack-l", h("p.muted", XN.t("app.launch.install_text")),
                        h("div.cluster",
                            h("a.btn.primary", { href: XN.router.href("app.install") }, XN.icon("plus"), XN.t("app.launch.install")),
                            h("a.btn", { href: XN.router.href("app.migration") }, XN.icon("refresh"), XN.t("app.launch.migration"))))),
                    XN.ui.card(XN.t("app.launch.find_title"), h("div.stack-l", h("p.muted", XN.t("app.launch.find_text")),
                        h("div.cluster",
                            h("button.btn", { type: "button", disabled: busy, onclick: function () { startScan(ctx, "system"); } }, XN.icon("search"), XN.t("app.launch.scan_system")),
                            h("button.btn", { type: "button", disabled: busy, onclick: function () { chooseFolder(ctx); } }, XN.icon("folder"), XN.t("app.launch.choose")))))),
                XN.ui.card(XN.t("app.launch.results"), results(ctx)),
                h("p.muted.xs", XN.t("app.launch.simulated")));
        },
    });
})();
