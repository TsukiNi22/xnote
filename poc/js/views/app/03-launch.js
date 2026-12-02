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

    /* one table of the bases found: Open ones can be opened, the others are refused with the reason */
    function foundTable(installs) {
        const rows = [];
        installs.forEach(function (inst) {
            const labels = app.baseLabels(inst.bases);
            inst.bases.forEach(function (b) { rows.push({ base: b, inst: inst, label: labels[b.id] }); });
        });
        return XN.ui.table({
            caption: XN.t("app.launch.results"), rows: rows, rowId: function (r) { return r.base.id; },
            cols: [
                { key: "base", label: XN.t("app.launch.col.base"), render: function (r) {
                    const enc = app.baseFlags(r.base).encrypted;
                    return h("span.cluster", XN.icon(enc ? "lock" : app.modeIcon(r.base.mode)), h("b", r.label), enc ? app.clearMark(r.base) : null);
                } },
                { key: "mode", label: XN.t("app.launch.col.mode"), render: function (r) { return app.baseFlags(r.base).encrypted ? XN.ui.dot("warn", XN.t("app.launch.refused." + refusal(r.base) + "_short")) : XN.ui.dot("ok", app.modeName(r.base.mode)); } },
                { key: "level", label: XN.t("app.launch.col.level"), render: function (r) { return XN.ui.levelBadge(r.base.level); } },
                { key: "where", label: XN.t("app.launch.col.where"), mono: true, render: function (r) { return r.inst.path; } },
                { key: "size", label: XN.t("app.launch.col.size"), align: "num", render: function (r) { return r.base.size; } },
            ],
            actions: function (r) {
                return app.baseFlags(r.base).encrypted
                    ? [{ label: XN.t("app.launch.why"), icon: "alert", onClick: function () { app.sensitiveFound(r.base); } }]
                    : [{ label: XN.t("ui.open"), icon: "unlock", onClick: function () { app.openBase(r.base); } }];
            },
        });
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
        if (!scan) { return XN.ui.state({ kind: "empty", icon: "search", title: XN.t("app.launch.idle"), text: XN.t("app.launch.idle_text") }); }
        if (scan.state === "running") {
            return h("div.stack-l", XN.ui.state({ kind: "loading", title: scan.kind === "system" ? XN.t("app.launch.scanning_system", { dir: ["/home", "/media", "/mnt", "/srv"][scan.step] || "/srv" }) : XN.t("app.launch.scanning_folder", { dir: scan.folder }) }),
                app.progress(scan.pct, XN.t("app.launch.scanning")));
        }
        const installs = scanInstalls(ctx.local);
        if (!installs.length) { return XN.ui.state({ kind: "empty", icon: "folder", title: XN.t("app.launch.none", { dir: scan.folder }), action: { label: XN.t("app.launch.install"), icon: "plus", href: XN.router.href("app.install") } }); }
        const total = installs.reduce(function (n, i) { return n + i.bases.length; }, 0);
        const locked = installs.reduce(function (n, i) { return n + i.bases.filter(function (b) { return app.isEncrypted(b); }).length; }, 0);
        return h("div", h("div.app-pad.stack-l",
            XN.ui.toolbar({ count: app.tn("app.launch.found", total, { installs: installs.length }) }),
            locked ? h("div.callout.warn", h("b", XN.t("app.launch.warn_title")), h("p", app.tn("app.launch.warn_text", locked))) : null),
            foundTable(installs));
    }

    /* the 3 modes as large cards: what each one is for, then "new base" */
    function modeCards() {
        return h("div.app-modes", ["notebook", "profiler", "vault"].map(function (m) {
            return h("a.app-mode", { href: XN.router.href("app.install"), "data-mode": m },
                h("span.app-mode-icon", XN.icon(app.modeIcon(m))),
                h("span.app-mode-name", app.modeName(m)),
                h("span.app-mode-desc", XN.t("mode.desc." + m)),
                h("span.app-mode-for", XN.t("app.launch.mode." + m)),
                h("span.app-mode-go", XN.t("app.launch.mode_new"), XN.icon("right")));
        }));
    }

    /* the bases opened last, across every install: one click opens an Open base, an encrypted one explains the refusal */
    function recentList() {
        const all = [];
        app.installs().forEach(function (inst) {
            const labels = app.baseLabels(inst.bases);
            inst.bases.forEach(function (b) { all.push({ base: b, label: labels[b.id] }); });
        });
        all.sort(function (a, b) { return String(b.base.opened).localeCompare(String(a.base.opened)); });
        return XN.ui.list(all.slice(0, 4).map(function (r) {
            const enc = app.baseFlags(r.base).encrypted;
            return { id: r.base.id, icon: enc ? "lock" : app.modeIcon(r.base.mode), title: r.label, sub: app.modeName(r.base.mode) + " · " + r.base.size,
                meta: XN.i18n.date(r.base.opened, "short"), badge: enc ? XN.ui.tag(XN.t("app.launch.refused_tag"), "warn") : null,
                onClick: enc ? function () { app.sensitiveFound(r.base); } : function () { app.openBase(r.base); } };
        }), { dense: true, empty: XN.ui.state({ kind: "empty", title: XN.t("app.launch.recent_empty") }) });
    }

    XN.views.register("app.launch", {
        titleKey: "app.nav.launch", icon: "home", nav: false, layout: "full",
        render: function (ctx) {
            const busy = ctx.local.scan && ctx.local.scan.state === "running";
            return XN.ui.page({ eyebrow: XN.t("app.launch.eyebrow"), title: XN.t("app.launch.title"), lead: XN.t("app.launch.lead"),
                primary: { label: XN.t("app.launch.install"), icon: "plus", href: XN.router.href("app.install") },
                secondary: [{ label: XN.t("app.launch.migration"), icon: "refresh", href: XN.router.href("app.migration") }] },
                XN.ui.section(XN.t("app.launch.modes"), null, modeCards()),
                h("div.app-two",
                    XN.ui.panel({ title: XN.t("app.launch.recent"), icon: "clock", flush: true }, recentList()),
                    XN.ui.panel({ title: XN.t("app.launch.find_title"), icon: "search",
                        actions: [{ label: XN.t("app.launch.scan_system"), icon: "search", disabled: busy, onClick: function () { startScan(ctx, "system"); } },
                            { label: XN.t("app.launch.choose"), icon: "folder", disabled: busy, onClick: function () { chooseFolder(ctx); } }] },
                        h("p.muted.small", XN.t("app.launch.find_text")))),
                XN.ui.panel({ title: XN.t("app.launch.results"), icon: "database", flush: !!(ctx.local.scan && ctx.local.scan.state === "done") }, results(ctx)),
                h("p.muted.xs", XN.t("app.launch.simulated")));
        },
    });
})();
